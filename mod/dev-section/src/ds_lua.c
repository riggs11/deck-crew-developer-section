/* ds_lua: see ds_lua.h. Hook audit and design: README.md next to this file. */
#include "ds_lua.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "ds_lua_chunk.h" /* static const char DS_LUA_CHUNK[]: made by tools/make_chunk.py from the chunk's .lua */

typedef void LuaState;
typedef int (*LuaCFn)(LuaState*);

enum { LUA_GLOBALS = -10002, LUA_T_TABLE = 5, LUA_T_STRING = 4, LUA_T_FUNCTION = 6, FAIL_CAP = 5, RUN_MS = 33,
       SURVEY_MS = 120000 };

static int (*l_pcall)(LuaState*, int, int, int);          /* the chain's next: the game's own call goes on through it */
static int (*l_loadbuffer)(LuaState*, const char*, size_t, const char*);
static int (*l_gettop)(LuaState*);
static void (*l_settop)(LuaState*, int);
static void (*l_pushstring)(LuaState*, const char*);
static void (*l_pushnil)(LuaState*);
static void (*l_pushnumber)(LuaState*, double);
static void (*l_pushcclosure)(LuaState*, LuaCFn, int);
static void (*l_rawget)(LuaState*, int);
static void (*l_rawset)(LuaState*, int);
static int (*l_type)(LuaState*, int);
static const char* (*l_tolstring)(LuaState*, int, size_t*);
static const void* (*l_topointer)(LuaState*, int);

static const HfApi* g_hf;
static HfMod* g_mod;
static uintptr_t g_target;          /* lua51.dll's lua_pcall, for unhook */
static const char* g_chunk = DS_LUA_CHUNK;
static size_t g_chunk_len = sizeof DS_LUA_CHUNK - 1;

/* inputs from dev-section's tick (any thread), under g_lock */
static SRWLOCK g_lock = SRWLOCK_INIT;
static float g_dt_acc;
static int g_hub, g_have_pos;
static volatile LONG g_closing;  /* 1: dev-section is unloading (written under g_lock, read as a hint by the detour) */
static float g_pos[3];

/* script-thread state (only the detour touches these, one call at a time through g_busy) */
static volatile LONG g_busy;
static volatile LONG g_stopped;     /* 1: the Lua is left alone for the session (passes straight through) */
static volatile LONG g_running;     /* 1: the last call told the Lua hub = 1 */
static volatile LONG g_closed;      /* 1: the close call for a shutdown has run (or was not needed) */
static DWORD g_script_thread;       /* the locked thread: set at a hub-up lock-in, released at hub down (Tester D1) */
/* every game Lua state our chunk went into (Tester B1: after a hub-down release a later visit can lock another state),
 * keyed by its globals table (a state's coroutines share it), with the thread it was loaded on and an L for the log.
 * The unload cleans each one; "done" only when none is left */
static struct { const void* g; DWORD thread; void* L; } g_states[8];
static volatile LONG g_nstates;
static ULONGLONG g_last_run;
static uint64_t g_detour_calls, g_ticks, g_close_calls;
static uint32_t g_loads, g_failures, g_hooked;
static char g_marker[96];           /* this DLL load's build marker, in the global __ds_lua_build while our chunk is in */

static volatile LONG g_final_close; /* 1: the failure stop came while the Lua was running: one last close call is owed */
static ULONGLONG g_init_ms;         /* when ds_lua_init ran: the state survey logs for the first SURVEY_MS */
static void* g_seen[16];            /* the lua_States seen in that time (each logged once) */
static int g_nseen;
static struct { void* L; int why; } g_refused[16]; /* states refused for lock-in, and why: each logged once (Tester) */
static int g_nrefused;
static ULONGLONG g_hub_since;       /* the first hub-up call seen: the copy-only fallback counts from it */
static ULONGLONG g_fallback_ms = 60000;

#define LOG(...) (g_hf && g_mod ? g_hf->log(g_mod, __VA_ARGS__) : (void)0)

static void global(LuaState* L, const char* name) { l_pushstring(L, name); l_rawget(L, LUA_GLOBALS); }

/* where EntityManager is reachable without calling any metamethod (run A, w7l: not a raw global; the companion pack found
 * the engine API under s3d): "_G", "s3d", "stingray", or NULL. Raw reads only, the stack is left as it was */
static const char* engine_route(LuaState* L, int top)
{
    const char* route = NULL;
    global(L, "EntityManager");
    if (l_type(L, -1) > 0) route = "_G";
    l_settop(L, top);
    static const char* const holders[] = {"s3d", "stingray"};
    for (int i = 0; !route && i < 2; ++i) {
        global(L, holders[i]);
        if (l_type(L, -1) == LUA_T_TABLE) {
            l_pushstring(L, "EntityManager");
            l_rawget(L, -2);
            if (l_type(L, -1) > 0) route = holders[i];
        }
        l_settop(L, top);
    }
    return route;
}

/* the first SURVEY_MS after init: every distinct lua_State through lua_pcall, once, with its thread and the route */
static void survey(LuaState* L, int top)
{
    if (g_nseen >= (int)(sizeof g_seen / sizeof g_seen[0]) || GetTickCount64() - g_init_ms > SURVEY_MS) return;
    for (int i = 0; i < g_nseen; ++i)
        if (g_seen[i] == L) return;
    g_seen[g_nseen++] = L;
    global(L, "stingray");
    int st = l_type(L, -1);
    l_settop(L, top);
    global(L, "s3d");
    int s3 = l_type(L, -1);
    l_settop(L, top);
    const char* route = engine_route(L, top);
    LOG("DSLUA C: state %d: L=%p thread %lu: stingray %s, s3d %s, EntityManager %s", g_nseen, L,
        (unsigned long)GetCurrentThreadId(), st == LUA_T_TABLE ? "a table" : st > 0 ? "set" : "nil",
        s3 == LUA_T_TABLE ? "a table" : s3 > 0 ? "set" : "nil", route ? route : "NOT reachable");
}

/* DsLuaLog(text): the Lua's lines into dev-section's log */
static int lua_log(LuaState* L)
{
    const char* s = l_tolstring(L, 1, NULL);
    LOG("DSLUA %s", s ? s : "(not a string)");
    return 0;
}

static void fail(LuaState* L, const char* what)
{
    const char* text = l_tolstring(L, -1, NULL);
    ++g_failures;
    LOG("DSLUA C: %s: %s (failure %u of %d)", what, text ? text : "(no message)", g_failures, FAIL_CAP);
    if (g_failures >= FAIL_CAP) {
        InterlockedExchange(&g_stopped, 1);
        if (InterlockedCompareExchange(&g_running, 0, 0)) InterlockedExchange(&g_final_close, 1);
        /* read back what the detour will do from now on */
        global(L, "DsLuaTick");
        int t = l_type(L, -1);
        LOG("DSLUA C: %d failures: the Lua is stopped for this session (read back: stopped %ld, DsLuaTick %s, %llu ticks, "
            "%u loads)", FAIL_CAP, (long)InterlockedCompareExchange(&g_stopped, 0, 0),
            t == LUA_T_FUNCTION ? "a function" : t == 0 ? "nil" : "not a function", (unsigned long long)g_ticks, g_loads);
    }
}

/* the chunk into this state once (again if the state lost it), and DsLuaLog beside it: 1 when DsLuaTick is there */
static void set_nil(LuaState* L, const char* name) { l_pushstring(L, name); l_pushnil(L); l_rawset(L, LUA_GLOBALS); }

/* 1 when the game's Lua holds THIS DLL load's chunk (the marker matches) */
static int marker_ours(LuaState* L, int top, char* other, size_t other_size)
{
    global(L, "__ds_lua_build");
    const char* m = l_type(L, -1) == LUA_T_STRING ? l_tolstring(L, -1, NULL) : NULL;
    int ours = m && strcmp(m, g_marker) == 0;
    if (other && other_size) snprintf(other, other_size, "%s", m ? m : "");
    l_settop(L, top);
    return ours;
}

/* our globals out of the game's Lua (the unload): only while they are this DLL load's */
static int state_index(LuaState* L)
{
    const void* g = l_topointer(L, LUA_GLOBALS);
    for (int i = 0; i < g_nstates; ++i)
        if (g_states[i].g == g) return i;
    return -1;
}

static int clear_globals(LuaState* L, int top)
{
    if (!marker_ours(L, top, NULL, 0)) return 0;
    set_nil(L, "DsLuaTick");
    set_nil(L, "DsLuaLog");
    set_nil(L, "__ds_lua_build");
    l_settop(L, top);
    LOG("DSLUA C: unload: DsLuaTick, DsLuaLog and __ds_lua_build taken out of the game's Lua (read back: marker %s)",
        marker_ours(L, top, NULL, 0) ? "STILL THERE" : "gone");
    return 1;
}

/* this DLL load's chunk into the state: once, again if the state lost it, and over any other build's (a reload leaves
 * the old DsLuaTick / DsLuaLog in _G; Tester B1). DsLuaLog is set fresh on every load. 1 when DsLuaTick is ours */
static int ensure_loaded(LuaState* L, int top)
{
    char other[96];
    int ours = marker_ours(L, top, other, sizeof other);
    global(L, "DsLuaTick");
    int have = ours && l_type(L, -1) == LUA_T_FUNCTION;
    l_settop(L, top);
    if (have) return 1;
    if (!ours && other[0] && g_failures == 0)
        LOG("DSLUA C: another build's chunk is in the game's Lua (%s): this one is loaded over it", other);
    l_pushstring(L, "DsLuaLog");
    l_pushcclosure(L, lua_log, 0);
    l_rawset(L, LUA_GLOBALS);
    if (l_loadbuffer(L, g_chunk, g_chunk_len, "=dev_section") || l_pcall(L, 0, 0, 0)) {
        fail(L, "the chunk did not load");
        l_settop(L, top);
        return 0;
    }
    ++g_loads;
    global(L, "DsLuaTick");
    have = l_type(L, -1) == LUA_T_FUNCTION;
    l_settop(L, top);
    if (have) {
        l_pushstring(L, "__ds_lua_build");
        l_pushstring(L, g_marker);
        l_rawset(L, LUA_GLOBALS);
        if (state_index(L) < 0 && g_nstates < (LONG)(sizeof g_states / sizeof g_states[0])) {
            g_states[g_nstates].g = l_topointer(L, LUA_GLOBALS);
            g_states[g_nstates].thread = GetCurrentThreadId();
            g_states[g_nstates].L = L;
            InterlockedIncrement(&g_nstates);
        }
    }
    if (!have) {
        l_pushstring(L, "the chunk ran but left no DsLuaTick function");
        fail(L, "the chunk did not load");
        l_settop(L, top);
        return 0;
    }
    LOG("DSLUA C: the chunk (%zu bytes) is loaded into the game's Lua (load %u, script thread %lu, build %s)", g_chunk_len,
        g_loads, (unsigned long)g_script_thread, g_marker);
    return 1;
}

static void call_tick(LuaState* L, int top, double dt, int hub, const float* pos, int have_pos)
{
    global(L, "DsLuaTick");
    l_pushnumber(L, dt);
    l_pushnumber(L, hub);
    for (int i = 0; i < 3; ++i) l_pushnumber(L, have_pos ? pos[i] : 0.0);
    if (l_pcall(L, 5, 0, 0)) fail(L, hub ? "the tick failed" : "the close call failed");
    else if (hub && ++g_ticks == 1) LOG("DSLUA C: the tick runs on the game's script thread (%lu)", (unsigned long)g_script_thread);
    l_settop(L, top);
}

static void run(LuaState* L)
{
    int top = l_gettop(L);
    survey(L, top);
    global(L, "stingray");
    int engine = l_type(L, -1) > 0; /* not nil: the game's script state, the engine API is in it */
    l_settop(L, top);
    if (!engine) return;

    AcquireSRWLockExclusive(&g_lock);
    double dt = g_dt_acc;
    g_dt_acc = 0;
    int closing = g_closing != 0, hub = g_hub && !closing, have_pos = g_have_pos;
    float pos[3] = {g_pos[0], g_pos[1], g_pos[2]};
    ReleaseSRWLockExclusive(&g_lock);

    int stopped = InterlockedCompareExchange(&g_stopped, 0, 0) != 0; /* read again after taking busy (Tester N3) */
    if (closing) {
        /* the unload: the close call if the Lua runs, then our globals out of the game's Lua (Tester B1) */
        /* the close call on the locked thread, then each state that holds our chunk cleaned when it calls (Tester B1) */
        if (g_script_thread && g_script_thread == GetCurrentThreadId() && InterlockedCompareExchange(&g_running, 0, 0)
            && !stopped) {
            ++g_close_calls;
            call_tick(L, top, dt, 0, pos, have_pos);
            InterlockedExchange(&g_running, 0);
            LOG("DSLUA C: close call %llu (unload) ran on the script thread", (unsigned long long)g_close_calls);
        }
        int i = state_index(L);
        if (i >= 0 && g_states[i].thread == GetCurrentThreadId()) {
            void* was = g_states[i].L;
            int cleared = clear_globals(L, top);
            global(L, "DsLuaTick");
            int t = l_type(L, -1);
            l_settop(L, top);
            g_states[i] = g_states[g_nstates - 1];
            InterlockedDecrement(&g_nstates);
            LOG("DSLUA C: cleaned L=%p (loaded as L=%p): DsLuaTick %s%s; %ld state(s) left", L, was,
                t == 0 ? "nil" : "STILL SET", cleared ? "" : " (another build's by now: left to it)",
                (long)InterlockedCompareExchange(&g_nstates, 0, 0));
        }
        if (!InterlockedCompareExchange(&g_running, 0, 0) && !InterlockedCompareExchange(&g_nstates, 0, 0))
            InterlockedExchange(&g_closed, 1);
        return;
    }
    if (stopped) {
        if (InterlockedExchange(&g_final_close, 0) && InterlockedCompareExchange(&g_running, 0, 0)) {
            /* the failure stop came while the Lua was running: one last close call so it can restore (Tester N4) */
            InterlockedExchange(&g_running, 0);
            ++g_close_calls;
            global(L, "DsLuaTick");
            l_pushnumber(L, dt);
            l_pushnumber(L, 0);
            for (int i = 0; i < 3; ++i) l_pushnumber(L, have_pos ? pos[i] : 0.0);
            int r = l_pcall(L, 5, 0, 0);
            const char* err = r ? l_tolstring(L, -1, NULL) : NULL;
            LOG("DSLUA C: the last close call after the stop %s%s", r ? "failed: " : "ran (the restore point)",
                r ? (err ? err : "(no message)") : "");
            l_settop(L, top);
        }
        return;
    }
    if (!hub) g_hub_since = 0; /* the copy-only fallback counts from this visit's hub-up only (Tester D1) */
    if (!g_script_thread) {
        /* lock in at the first hub-up call (Tester N2) whose state reaches EntityManager (run A: the first one did not
         * reach it as a raw global; the lock waits until the check passes) */
        if (!hub) return;
        ULONGLONG now = GetTickCount64();
        if (!g_hub_since) g_hub_since = now;
        const char* route = engine_route(L, top);
        /* Code Research (Game Survey, VERIFIED): the game's own state has the engine API as plain globals, s3d is a copy.
         * A state with only the copy is most likely another loader's (run A locked on one): wait for the game's own,
         * and take a copy-only state only after g_fallback_ms of hub-up without one */
        int copy_only = route && strcmp(route, "_G") != 0;
        int fallback = copy_only && now - g_hub_since >= g_fallback_ms;
        if (!route || (copy_only && !fallback)) {
            int why = route ? 2 : 1, seen = 0;
            for (int i = 0; i < g_nrefused && !seen; ++i) seen = g_refused[i].L == L && g_refused[i].why == why;
            if (!seen && g_nrefused < (int)(sizeof g_refused / sizeof g_refused[0])) {
                g_refused[g_nrefused].L = L;
                g_refused[g_nrefused].why = why;
                ++g_nrefused;
                if (!route)
                    LOG("DSLUA C: L=%p thread %lu: EntityManager not reachable (_G, s3d, stingray): not locked on it", L,
                        (unsigned long)GetCurrentThreadId());
                else
                    LOG("DSLUA C: L=%p thread %lu: EntityManager only via %s, not a plain global: not the game's own "
                        "state (GUESS: another loader's); waiting up to %llu s for one with plain globals", L,
                        (unsigned long)GetCurrentThreadId(), route, (unsigned long long)(g_fallback_ms / 1000));
            }
            return;
        }
        g_script_thread = GetCurrentThreadId();
        LOG("DSLUA C: script thread %lu locked on L=%p (EntityManager found via %s%s)", (unsigned long)g_script_thread, L,
            route, fallback ? "; FALLBACK: no state with plain globals came in time" : "");
    }
    if (hub) {
        if (ensure_loaded(L, top)) {
            call_tick(L, top, dt, 1, pos, have_pos);
            if (!InterlockedCompareExchange(&g_stopped, 0, 0)) InterlockedExchange(&g_running, 1);
        }
    } else {
        if (InterlockedCompareExchange(&g_running, 0, 0)) {
            /* the hub went down: one call with hub = 0, so the Lua restores here */
            ++g_close_calls;
            call_tick(L, top, dt, 0, pos, have_pos);
            InterlockedExchange(&g_running, 0);
            LOG("DSLUA C: close call %llu (hub down) ran on the script thread", (unsigned long long)g_close_calls);
        }
        /* release the lock, so the next hub-up checks the states afresh: a fallback lock on a copy-only state never
         * outlives its visit (Tester D1). The refusals are logged again on the next visit */
        LOG("DSLUA C: hub down: the lock on thread %lu is released (the next hub-up locks afresh)",
            (unsigned long)g_script_thread);
        g_script_thread = 0;
        g_nrefused = 0;
    }
}

static int pcall_detour(LuaState* L, int nargs, int nresults, int errfunc)
{
    ++g_detour_calls; /* a hint only (not under the lock): the test reads it after the calls */
    LONG closing = InterlockedCompareExchange(&g_closing, 0, 0);
    LONG stopped = InterlockedCompareExchange(&g_stopped, 0, 0);
    int owed = closing ? !InterlockedCompareExchange(&g_closed, 0, 0) : (stopped && g_final_close);
    if (L && (owed || !stopped) && !InterlockedExchange(&g_busy, 1)) {
        ULONGLONG now = GetTickCount64();
        /* at the unload any thread may come in: each loaded state is cleaned on its own thread (Tester B1) */
        if ((owed || now - g_last_run >= RUN_MS)
            && (closing || !g_script_thread || g_script_thread == GetCurrentThreadId())) {
            g_last_run = now;
            run(L);
        }
        InterlockedExchange(&g_busy, 0);
    }
    return l_pcall(L, nargs, nresults, errfunc);
}

int ds_lua_init(const HfApi* hf, HfMod* mod)
{
    if (g_hooked) return 1; /* a second call (a retry from main.c) never hooks twice */
    g_hf = hf;
    g_mod = mod;
    HMODULE lua = GetModuleHandleA("lua51.dll");
    if (!lua) { LOG("DSLUA C: off: lua51.dll is not loaded yet"); return 0; }
#define GET(var, name) (*(FARPROC*)&(var) = GetProcAddress(lua, name))
    FARPROC pcall = GetProcAddress(lua, "lua_pcall");
    GET(l_loadbuffer, "luaL_loadbuffer");
    GET(l_gettop, "lua_gettop");
    GET(l_settop, "lua_settop");
    GET(l_pushstring, "lua_pushstring");
    GET(l_pushnil, "lua_pushnil");
    GET(l_pushnumber, "lua_pushnumber");
    GET(l_pushcclosure, "lua_pushcclosure");
    GET(l_rawget, "lua_rawget");
    GET(l_rawset, "lua_rawset");
    GET(l_type, "lua_type");
    GET(l_tolstring, "lua_tolstring");
    GET(l_topointer, "lua_topointer");
#undef GET
    if (!pcall || !l_loadbuffer || !l_gettop || !l_settop || !l_pushstring || !l_pushnil || !l_pushnumber || !l_pushcclosure || !l_rawget
        || !l_rawset || !l_type || !l_tolstring || !l_topointer || !hf->hook) {
        LOG("DSLUA C: off: lua51.dll does not export the Lua calls needed");
        return 0;
    }
    /* this DLL load's marker: our code's address, the moment, the chunk's hash. A reload differs in at least one */
    LARGE_INTEGER qpc;
    QueryPerformanceCounter(&qpc);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < g_chunk_len; ++i) h = (h ^ (uint8_t)g_chunk[i]) * 16777619u;
    snprintf(g_marker, sizeof g_marker, "ds_lua %p %llx %08x", (void*)lua_log, (unsigned long long)qpc.QuadPart, h);
    g_init_ms = GetTickCount64();
    g_target = (uintptr_t)pcall;
    if (hf->hook(mod, g_target, (void*)pcall_detour, (void**)&l_pcall) != 0 || !l_pcall) {
        l_pcall = NULL;
        LOG("DSLUA C: off: lua_pcall could not be hooked");
        return 0;
    }
    g_hooked = 1;
    LOG("DSLUA C: on: the chunk (%zu bytes) runs from the game's lua_pcall, about %d times a second, while the hub is up",
        g_chunk_len, 1000 / RUN_MS);
    return 1;
}

void ds_lua_tick(float dt, int hub, const float* pos)
{
    AcquireSRWLockExclusive(&g_lock);
    if (dt > 0 && dt < 10) g_dt_acc += dt;
    g_hub = hub ? 1 : 0;
    g_have_pos = pos != NULL;
    if (pos) memcpy(g_pos, pos, sizeof g_pos);
    ReleaseSRWLockExclusive(&g_lock);
}

void ds_lua_shutdown(void)
{
    if (!g_hooked) return;
    AcquireSRWLockExclusive(&g_lock);
    g_closing = 1;
    ReleaseSRWLockExclusive(&g_lock);
    /* the close call has to run on the script thread: wait for the next lua_pcall there (about 33 ms), at most 500 ms */
    int waited = 0;
    /* a script-thread call is needed while the Lua runs (the close call) or our globals are in the game's Lua (B1) */
    if (InterlockedCompareExchange(&g_running, 0, 0) || InterlockedCompareExchange(&g_nstates, 0, 0)) {
        while (!InterlockedCompareExchange(&g_closed, 0, 0) && waited < 500) { Sleep(10); waited += 10; }
    } else {
        InterlockedExchange(&g_closed, 1);
    }
    int closed = (int)InterlockedCompareExchange(&g_closed, 0, 0);
    InterlockedExchange(&g_stopped, 1); /* from here the detour passes straight through */
    int unhooked = g_hf->size >= offsetof(HfApi, unhook) + sizeof g_hf->unhook && g_hf->unhook
        && g_hf->unhook(g_mod, g_target) == 0;
    /* a call already inside the detour finishes: wait for it before the DLL can go */
    int spin = 0;
    while (InterlockedCompareExchange(&g_busy, 0, 0) && spin < 500) { Sleep(1); ++spin; }
    char left[160] = "";
    LONG n = InterlockedCompareExchange(&g_nstates, 0, 0);
    for (int i = 0; i < n && strlen(left) < sizeof left - 32; ++i)
        snprintf(left + strlen(left), sizeof left - strlen(left), "%sL=%p (thread %lu)", i ? ", " : "", g_states[i].L,
                 (unsigned long)g_states[i].thread);
    LOG("DSLUA C: shutdown: close call and cleanup %s%s%s (%d ms), hook %s, detour %s", closed ? "done (every state clean)"
        : InterlockedCompareExchange(&g_running, 0, 0) ? "NOT RUN in time (the close call never came: the restore is lost)"
                                                       : "NOT FINISHED in time (the close call ran)",
        n ? "; still holding our globals (the next build loads over them): " : "", n ? left : "", waited, unhooked ? "removed" : "left in the chain (passes through)",
        InterlockedCompareExchange(&g_busy, 0, 0) ? "STILL BUSY" : "idle");
    g_hooked = 0;
}

void ds_lua_stats(DsLuaStats* out)
{
    AcquireSRWLockExclusive(&g_lock);
    out->detour_calls = g_detour_calls;
    out->ticks = g_ticks;
    out->close_calls = g_close_calls;
    out->loads = g_loads;
    out->failures = g_failures;
    out->stopped = (uint32_t)g_stopped;
    out->running = (uint32_t)g_running;
    out->hooked = g_hooked;
    out->script_thread = g_script_thread;
    ReleaseSRWLockExclusive(&g_lock);
}

#ifdef DS_LUA_TEST
void ds_lua_test_chunk(const char* text) { g_chunk = text; g_chunk_len = strlen(text); }
void ds_lua_test_reset(void)
{
    g_stopped = g_running = g_closed = g_busy = 0;
    g_closing = g_hub = 0;
    g_failures = g_loads = 0;
    g_ticks = g_close_calls = g_detour_calls = 0;
    g_script_thread = 0;
    g_nstates = 0;
    g_last_run = 0;
    g_final_close = 0;
    g_nseen = 0;
    g_nrefused = 0;
    g_hub_since = 0;
    g_fallback_ms = 60000;
}
void ds_lua_test_fallback_ms(unsigned long long ms) { g_fallback_ms = ms; }
#endif
