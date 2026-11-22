/* Offline test of ds_lua.c with the game's own bin/lua51.dll (LuaJIT, loaded into this exe): a fake HfApi whose hook
 * records the detour and hands back the real lua_pcall, a Lua state with stub engine globals, and "game calls" made
 * through the detour as the game's script glue would. Run: tests/run.sh (zig cc, x64). argv[1] = the lua51.dll path. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "ds_lua.h"

void ds_lua_test_chunk(const char* text);
void ds_lua_test_reset(void);
void ds_lua_test_fallback_ms(unsigned long long ms);

typedef void LuaState;
typedef int (*LuaCFn)(LuaState*);
static LuaState* (*newstate)(void);
static void (*openlibs)(LuaState*);
static int (*loadstring_)(LuaState*, const char*);
static int (*pcall_real)(LuaState*, int, int, int);
static int (*gettop)(LuaState*);
static void (*settop)(LuaState*, int);
static double (*tonumber_)(LuaState*, int);
static void (*pushnumber)(LuaState*, double);
static void (*pushstring)(LuaState*, const char*);
static void (*pushnil)(LuaState*);
static void (*pushcclosure)(LuaState*, LuaCFn, int);
static void (*rawset)(LuaState*, int);
static const char* (*tolstring_)(LuaState*, int, size_t*);

static int (*detour)(LuaState*, int, int, int);
static int failures, hooks, unhooks;
static char logbuf[64][512];
static int nlog;

static void fake_log(HfMod* m, const char* fmt, ...)
{
    (void)m;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(logbuf[nlog % 64], sizeof logbuf[0], fmt, ap);
    va_end(ap);
    printf("  log: %s\n", logbuf[nlog % 64]);
    ++nlog;
}
static int fake_hook(HfMod* m, uintptr_t target, void* det, void** original)
{
    (void)m;
    detour = (int (*)(LuaState*, int, int, int))det;
    *original = (void*)target; /* the chain's next = the real lua_pcall */
    ++hooks;
    return 0;
}
static int fake_unhook(HfMod* m, uintptr_t target) { (void)m; (void)target; ++unhooks; return 0; }

static void check(int cond, const char* what)
{
    if (!cond) { ++failures; printf("FAIL: %s\n", what); }
}
static int logged(const char* part, int from)
{
    for (int i = from; i < nlog; ++i)
        if (strstr(logbuf[i % 64], part)) return 1;
    return 0;
}

static LuaState* L;

/* one "game call": a Lua function adding its two arguments, called through the detour with 1 result */
static int game_call(void)
{
    int top = gettop(L);
    loadstring_(L, "local a, b = ... return a + b");
    pushnumber(L, 2);
    pushnumber(L, 3);
    int r = detour(L, 2, 1, 0);
    int ok = r == 0 && gettop(L) == top + 1 && tonumber_(L, -1) == 5.0;
    settop(L, top);
    return ok;
}

/* a game call on a given state (for calls from another thread, which must not touch the shared L) */
static int game_call_on(LuaState* S)
{
    int top = gettop(S);
    loadstring_(S, "local a, b = ... return a + b");
    pushnumber(S, 2);
    pushnumber(S, 3);
    int r = detour(S, 2, 1, 0);
    int ok = r == 0 && gettop(S) == top + 1 && tonumber_(S, -1) == 5.0;
    settop(S, top);
    return ok;
}
/* one persistent worker thread (a game script thread of its own): each request runs one game call on a state there */
static HANDLE w_go, w_done, w_thread;
static LuaState* w_state;
static DWORD WINAPI worker_loop(LPVOID p)
{
    (void)p;
    for (;;) {
        WaitForSingleObject(w_go, INFINITE);
        if (!w_state) return 0;
        game_call_on(w_state);
        SetEvent(w_done);
    }
}
static void call_from_other_thread(LuaState* S)
{
    if (!w_thread) {
        w_go = CreateEventA(NULL, FALSE, FALSE, NULL);
        w_done = CreateEventA(NULL, FALSE, FALSE, NULL);
        w_thread = CreateThread(NULL, 0, worker_loop, NULL, 0, NULL);
    }
    w_state = S;
    SetEvent(w_go);
    WaitForSingleObject(w_done, INFINITE);
}

static int reenter(LuaState* S) { (void)S; check(game_call(), "a game call from inside our tick still works"); return 0; }

static DWORD WINAPI other_thread(LPVOID p) { (void)p; game_call(); return 0; }
static DWORD WINAPI shutdown_thread(LPVOID p) { (void)p; ds_lua_shutdown(); return 0; }

static void stats(DsLuaStats* s) { ds_lua_stats(s); }

/* type(<global>) as Lua sees it, read straight from the state (not through the detour) */
static char typebuf[32];
static const char* gtype(const char* name)
{
    char code[96];
    snprintf(code, sizeof code, "return type(rawget(_G, '%s'))", name);
    int top = gettop(L);
    loadstring_(L, code);
    pcall_real(L, 0, 1, 0);
    snprintf(typebuf, sizeof typebuf, "%s", tolstring_(L, -1, NULL));
    settop(L, top);
    return typebuf;
}
static void clear_tick(void) { pushstring(L, "DsLuaTick"); pushnil(L); rawset(L, -10002); }
static DWORD WINAPI hub_up_thread(LPVOID p) { (void)p; Sleep(60); game_call(); return 0; }

int main(int argc, char** argv)
{
    HMODULE lua = LoadLibraryA(argc > 1 ? argv[1] : "lua51.dll");
    if (!lua) { printf("FAIL: lua51.dll did not load\n"); return 1; }
#define GET(v, n) (*(FARPROC*)&(v) = GetProcAddress(lua, n))
    GET(newstate, "luaL_newstate"); GET(openlibs, "luaL_openlibs"); GET(loadstring_, "luaL_loadstring");
    GET(pcall_real, "lua_pcall"); GET(gettop, "lua_gettop"); GET(settop, "lua_settop"); GET(tonumber_, "lua_tonumber");
    GET(pushnumber, "lua_pushnumber"); GET(pushstring, "lua_pushstring"); GET(pushnil, "lua_pushnil");
    GET(pushcclosure, "lua_pushcclosure"); GET(rawset, "lua_rawset"); GET(tolstring_, "lua_tolstring");
#undef GET
    L = newstate();
    if (!L) { printf("FAIL: luaL_newstate\n"); return 1; }
    openlibs(L);

    static HfApi api;
    memset(&api, 0, sizeof api);
    api.size = sizeof api;
    api.log = fake_log;
    api.hook = fake_hook;
    api.unhook = fake_unhook;
    void* fake_mod_storage[1] = {&api};
    HfMod* mod = (HfMod*)fake_mod_storage;

    /* not the game's state yet: no stingray global */
    check(ds_lua_init(&api, mod) == 1 && hooks == 1 && detour, "init hooks lua_pcall");
    check(logged("DSLUA C: on:", 0), "on line");
    check(ds_lua_init(&api, mod) == 1 && hooks == 1, "a second init does not hook twice");
    float pos[3] = {1.5f, 2.0f, -3.0f};
    ds_lua_tick(0.033f, 1, pos);
    check(game_call(), "a game call passes through (no stingray)");
    DsLuaStats s;
    stats(&s);
    check(s.loads == 0 && s.ticks == 0, "nothing runs in a state without the engine API");

    /* run A (w7l): a state with stingray but no reachable EntityManager is never locked on */
    loadstring_(L, "stingray = {}");
    pcall_real(L, 0, 0, 0);
    int mark0 = nlog;
    ds_lua_tick(0.033f, 1, pos);
    for (int i = 0; i < 3; ++i) { Sleep(50); game_call(); }
    stats(&s);
    check(s.loads == 0 && s.script_thread == 0, "no lock-in without a reachable EntityManager");
    check(logged("EntityManager not reachable (_G, s3d, stingray): not locked on it", mark0), "the refusal is logged");
    check(logged("state 1: L=", 0) && logged("stingray nil, s3d nil, EntityManager NOT reachable", 0), "the state survey line (once per state, when first seen)");

    /* a state with the engine API only under s3d (run A locked on one: GUESS another loader's): refused, waiting */
    loadstring_(L, "s3d = {Application = {main_world = function() return 'w' end},"
        " World = {entities = function() return {1, 2} end, units = function() return {1, 2, 3} end},"
        " EntityManager = {shading_environment_blend_component = function() return {instances = function(self, e)"
        " if e == 1 then return {7} end return {} end} end}, Unit = {}, Light = {}, Vector3 = {}, ShadingEnvironment = {}}");
    pcall_real(L, 0, 0, 0);
    mark0 = nlog;
    for (int i = 0; i < 3; ++i) { Sleep(50); game_call(); }
    stats(&s);
    check(s.loads == 0 && s.script_thread == 0, "a copy-only state is not locked on (before the fallback)");
    check(logged("EntityManager only via s3d, not a plain global: not the game's own state", mark0), "its refusal line");
    /* two refused states alternating: each is logged once, not on every call (Tester) */
    {
        LuaState* L2 = newstate();
        openlibs(L2);
        LuaState* keep = L;
        L = L2;
        loadstring_(L, "stingray = {}");
        pcall_real(L, 0, 0, 0);
        L = keep;
        int before = nlog;
        for (int i = 0; i < 6; ++i) {
            Sleep(50);
            L = (i & 1) ? L2 : keep;
            game_call();
        }
        L = keep;
        int refusals = 0;
        for (int i = before; i < nlog; ++i)
            if (strstr(logbuf[i % 64], "not locked on it") || strstr(logbuf[i % 64], "not a plain global")) ++refusals;
        check(refusals == 1, "two alternating refused states: one new refusal line (the s3d one was logged above)");
    }
    /* the game's own state (Code Research, VERIFIED): plain globals, s3d a copy */
    loadstring_(L, "for k, v in pairs(s3d) do rawset(_G, k, v) end");
    pcall_real(L, 0, 0, 0);
    ds_lua_tick(0.033f, 0, pos);

    /* hub down at first: inert */
    ds_lua_tick(0.033f, 0, pos);
    Sleep(50);
    check(game_call(), "game call with the hub down");
    stats(&s);
    check(s.loads == 0 && s.ticks == 0, "the hub down: the chunk is not even loaded");

    /* hub up: the chunk loads, the tick runs, the probe reads */
    int mark = nlog;
    ds_lua_tick(0.033f, 1, pos);
    Sleep(50);
    check(game_call(), "game call with the hub up (the game's result intact)");
    stats(&s);
    check(s.loads == 1 && s.ticks == 1, "loaded once, one tick");
    check(logged("DSLUA on via lua_pcall: EntityManager found (_G), World found (_G)", mark), "the chunk's on line");
    check(logged("locked on L=", mark) && logged("(EntityManager found via _G)", mark), "locked on the game's own state");
    check(logged("ffi ok", mark) && logged("; env _G", mark), "ffi / _G");
    check(logged("hub up: player at (1.5 2.0 -3.0)", mark), "the player position reaches the Lua");
    check(logged("probe (read only): 2 entities, 1 shading-environment instances, 3 units, blend component found", mark),
          "the probe line");
    check(logged("the tick runs on the game's script thread", mark), "the script thread line");
    check(logged("io found (_G), os found (_G)", mark), "raw globals still found first");

    /* the 33 ms throttle */
    check(game_call() && game_call(), "two quick game calls");
    stats(&s);
    check(s.ticks == 1, "no tick within 33 ms");
    Sleep(50);
    ds_lua_tick(0.04f, 1, pos);
    game_call();
    stats(&s);
    check(s.ticks == 2, "the next tick after 33 ms");

    /* another thread: never runs the Lua (locked to the first script thread) */
    Sleep(50); /* past the throttle, so only the thread check can stop it */
    HANDLE t = CreateThread(NULL, 0, other_thread, NULL, 0, NULL);
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
    stats(&s);
    check(s.ticks == 2, "no tick from another thread");

    /* the chunk lost from the state (a reload): loaded again */
    pushstring(L, "DsLuaTick"); pushnil(L); rawset(L, -10002);
    Sleep(50);
    game_call();
    stats(&s);
    check(s.loads == 2 && s.ticks == 3, "loaded again when DsLuaTick is gone");

    /* hub 1 -> 0: exactly one close call, then nothing */
    mark = nlog;
    ds_lua_tick(0.033f, 0, pos);
    Sleep(50);
    game_call();
    Sleep(50);
    game_call();
    stats(&s);
    check(s.close_calls == 1 && s.running == 0 && s.ticks == 3, "one close call at hub 0");
    check(logged("DSLUA hub down: the close call", mark) && logged("close call 1 (hub down) ran on the script thread", mark),
          "the close call lines");
    /* back up: no reload, ticks again */
    ds_lua_tick(0.033f, 1, pos);
    Sleep(50);
    game_call();
    stats(&s);
    if (!(s.loads == 2 && s.ticks == 4 && s.running == 1))
        printf("  stats: loads %u ticks %llu running %u\n", s.loads, (unsigned long long)s.ticks, s.running);
    check(s.loads == 2 && s.ticks == 4 && s.running == 1, "hub back up: ticks, same load");

    /* re-entrancy: our tick makes a game call (through the detour): it passes through, no nested tick */
    ds_lua_test_reset();
    pushstring(L, "Reenter"); pushcclosure(L, reenter, 0); rawset(L, -10002);
    ds_lua_test_chunk("DsLuaTick = function(dt, hub) if hub == 1 then Reenter() end end");
    pushstring(L, "DsLuaTick"); pushnil(L); rawset(L, -10002);
    ds_lua_tick(0.033f, 1, pos);
    Sleep(50);
    check(game_call(), "the outer game call");
    stats(&s);
    check(s.ticks == 1 && s.failures == 0, "re-entered call passed through, one tick, no failure");

    /* five failures stop it, with the read-back line; game calls still work */
    ds_lua_test_reset();
    ds_lua_test_chunk("DsLuaTick = function(dt, hub) error('boom') end");
    pushstring(L, "DsLuaTick"); pushnil(L); rawset(L, -10002);
    mark = nlog;
    ds_lua_tick(0.033f, 1, pos);
    for (int i = 0; i < 8; ++i) { Sleep(50); check(game_call(), "game call while the tick fails"); }
    stats(&s);
    check(s.failures == 5 && s.stopped == 1, "stopped at five failures");
    check(logged("the tick failed: [string \"dev_section\"]", mark) || logged("the tick failed: dev_section:1: boom", mark),
          "the error text is logged");
    check(logged("5 failures: the Lua is stopped for this session (read back: stopped 1, DsLuaTick a function", mark),
          "the stop line with its read-back");
    /* a chunk that does not load counts too */
    ds_lua_test_reset();
    ds_lua_test_chunk("this is not lua");
    pushstring(L, "DsLuaTick"); pushnil(L); rawset(L, -10002);
    ds_lua_tick(0.033f, 1, pos);
    mark = nlog;
    for (int i = 0; i < 6; ++i) { Sleep(50); game_call(); }
    stats(&s);
    check(s.failures == 5 && s.stopped == 1 && s.loads == 0, "a syntax error stops it at five");
    check(logged("the chunk did not load", mark) && logged("DsLuaTick nil", mark), "load failure lines");

    /* shutdown while running: the close call runs on the script thread (this one), then the hook comes out */
    ds_lua_test_reset();
    /* the close call skips the throttle, so a game call from inside it must be stopped by the busy flag alone */
    ds_lua_test_chunk("DsLuaTick = function(dt, hub) if hub == 0 then DsLuaLog('restored on close') Reenter() end end");
    pushstring(L, "DsLuaTick"); pushnil(L); rawset(L, -10002);
    ds_lua_tick(0.033f, 1, pos);
    Sleep(50);
    game_call();
    stats(&s);
    check(s.running == 1, "running before the shutdown");
    mark = nlog;
    t = CreateThread(NULL, 0, shutdown_thread, NULL, 0, NULL);
    for (int i = 0; i < 50 && WaitForSingleObject(t, 0) == WAIT_TIMEOUT; ++i) { Sleep(10); game_call(); }
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
    stats(&s);
    check(s.close_calls == 1 && unhooks == 1 && s.hooked == 0, "shutdown: one close call, unhooked");
    check(logged("DSLUA restored on close", mark) && logged("shutdown: close call and cleanup done", mark) && logged("hook removed", mark),
          "shutdown lines");
    check(game_call(), "after the shutdown the game call still works (passes through)");

    /* shutdown with nothing running returns at once */
    ds_lua_test_reset();
    check(ds_lua_init(&api, mod) == 1, "init again");
    DWORD t0 = GetTickCount();
    ds_lua_shutdown();
    check(GetTickCount() - t0 < 100 && unhooks == 2, "shutdown when not running is immediate");

    /* ---- Tester B1: a reload leaves the old build's globals; the new build loads over them ---- */
    ds_lua_shutdown();
    ds_lua_test_reset();
    ds_lua_test_chunk("DsLuaTick = function(dt, hub) if hub == 1 then DsLuaLog('V1 tick') end end");
    clear_tick();
    check(ds_lua_init(&api, mod) == 1, "V1 init");
    ds_lua_tick(0.033f, 1, pos);
    Sleep(50);
    game_call();
    check(!strcmp(gtype("__ds_lua_build"), "string"), "the build marker is in the game's Lua");
    ds_lua_shutdown(); /* no script-thread call during it: an unclean unload, the globals stay */
    check(!strcmp(gtype("DsLuaTick"), "function"), "after an unclean unload the old DsLuaTick is still there");
    ds_lua_test_reset();
    ds_lua_test_chunk("DsLuaTick = function(dt, hub) if hub == 1 then DsLuaLog('V2 tick') end end");
    mark = nlog;
    check(ds_lua_init(&api, mod) == 1, "V2 init (a new marker)");
    ds_lua_tick(0.033f, 1, pos);
    Sleep(50);
    game_call();
    check(logged("another build's chunk is in the game's Lua", mark), "the reload is logged");
    check(logged("DSLUA V2 tick", mark) && !logged("DSLUA V1 tick", mark), "V2's chunk runs, V1's does not");
    stats(&s);
    check(s.loads == 1, "V2 loaded its chunk once");

    /* a clean unload with the hub down: the cleanup call takes our globals out of the game's Lua */
    ds_lua_tick(0.033f, 0, pos);
    Sleep(50);
    game_call(); /* the close call */
    mark = nlog;
    t = CreateThread(NULL, 0, shutdown_thread, NULL, 0, NULL);
    for (int i = 0; i < 50 && WaitForSingleObject(t, 0) == WAIT_TIMEOUT; ++i) { Sleep(10); game_call(); }
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
    check(logged("taken out of the game's Lua (read back: marker gone)", mark), "the cleanup line with its read-back");
    check(!strcmp(gtype("DsLuaTick"), "nil") && !strcmp(gtype("DsLuaLog"), "nil") && !strcmp(gtype("__ds_lua_build"), "nil"),
          "DsLuaTick, DsLuaLog and the marker are gone after a clean unload");
    check(logged("close call and cleanup done", mark), "shutdown done");

    /* Tester N2: the script thread is locked in at the first hub-up call, not at boot */
    ds_lua_test_reset();
    ds_lua_test_chunk("DsLuaTick = function(dt, hub) end");
    check(ds_lua_init(&api, mod) == 1, "init for N2");
    ds_lua_tick(0.033f, 0, pos);
    for (int i = 0; i < 3; ++i) { Sleep(50); game_call(); } /* boot-time calls on this thread, hub down */
    stats(&s);
    check(s.script_thread == 0, "no thread locked in while the hub is down");
    mark = nlog;
    ds_lua_tick(0.033f, 1, pos);
    t = CreateThread(NULL, 0, hub_up_thread, NULL, 0, NULL);
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
    stats(&s);
    check(s.script_thread != 0 && s.script_thread != GetCurrentThreadId() && s.ticks == 1,
          "locked in on the thread of the first hub-up call");
    check(logged("locked on L=", mark) && logged("EntityManager found via _G", mark), "the lock-in is logged");
    Sleep(50);
    game_call();
    stats(&s);
    check(s.ticks == 1, "this thread no longer runs the Lua");
    ds_lua_shutdown();

    /* the fallback: only a copy-only state for the whole wait: it is taken, and the line says FALLBACK */
    {
        LuaState* L3 = newstate();
        openlibs(L3);
        LuaState* keep = L;
        L = L3;
        loadstring_(L, "stingray = {} s3d = {EntityManager = {}}");
        pcall_real(L, 0, 0, 0);
        ds_lua_test_reset();
        ds_lua_test_fallback_ms(150);
        ds_lua_test_chunk("DsLuaTick = function(dt, hub) end");
        check(ds_lua_init(&api, mod) == 1, "init for the fallback");
        mark = nlog;
        ds_lua_tick(0.033f, 1, pos);
        Sleep(50);
        game_call();
        stats(&s);
        check(s.script_thread == 0, "not taken before the wait is over");
        for (int i = 0; i < 4; ++i) { Sleep(60); game_call(); }
        stats(&s);
        check(s.script_thread != 0 && s.loads == 1, "taken after the wait");
        check(logged("(EntityManager found via s3d; FALLBACK: no state with plain globals came in time)", mark),
              "the fallback is logged");
        ds_lua_shutdown();
        L = keep;
    }

    /* Tester D1: a fallback lock never outlives its visit, and the wait counts from each visit's hub-up */
    {
        LuaState* Lc = newstate(); /* copy-only */
        openlibs(Lc);
        LuaState* Lp = newstate(); /* the game's own: plain globals */
        openlibs(Lp);
        LuaState* keep = L;
        L = Lc;
        loadstring_(L, "stingray = {} s3d = {EntityManager = {}}");
        pcall_real(L, 0, 0, 0);
        L = Lp;
        loadstring_(L, "stingray = {} EntityManager = {} s3d = {EntityManager = {}}");
        pcall_real(L, 0, 0, 0);
        ds_lua_test_reset();
        ds_lua_test_fallback_ms(200);
        ds_lua_test_chunk("DsLuaTick = function(dt, hub) end");
        check(ds_lua_init(&api, mod) == 1, "init for D1");
        /* visit 1: only the copy-only state calls: taken by the fallback after 200 ms */
        L = Lc;
        ds_lua_tick(0.033f, 1, pos);
        for (int i = 0; i < 6; ++i) { Sleep(60); game_call(); }
        stats(&s);
        check(s.script_thread != 0, "visit 1: the fallback took the copy-only state");
        /* hub down: the close call, then the lock is released */
        mark = nlog;
        ds_lua_tick(0.033f, 0, pos);
        Sleep(60);
        game_call();
        stats(&s);
        check(s.script_thread == 0 && logged("the lock on thread", mark) && logged("is released", mark),
              "hub down releases the lock");
        Sleep(400); /* longer than the fallback wait, all of it with the hub down */
        /* visit 2: the copy-only state first: refused again (the wait restarts), then the game's state locks via _G */
        mark = nlog;
        ds_lua_tick(0.033f, 1, pos);
        Sleep(60);
        game_call();
        stats(&s);
        check(s.script_thread == 0, "visit 2: the copy-only state is not taken at once (the wait restarts)");
        check(logged("only via s3d, not a plain global", mark), "visit 2: its refusal is logged again");
        L = Lp;
        Sleep(60);
        game_call();
        check(logged("(EntityManager found via _G)", mark), "visit 2: the game's own state locks");
        /* Tester B1: the chunk is now in both states (visit 1: Lc, visit 2: Lp). The unload cleans each one as it calls */
        ds_lua_tick(0.033f, 0, pos);
        Sleep(60);
        game_call(); /* hub down: released */
        L = Lc;
        check(!strcmp(gtype("DsLuaTick"), "function"), "B1 setup: visit 1's state still holds the chunk");
        L = Lp;
        check(!strcmp(gtype("DsLuaTick"), "function"), "B1 setup: visit 2's state holds it too");
        mark = nlog;
        t = CreateThread(NULL, 0, shutdown_thread, NULL, 0, NULL);
        for (int i = 0; i < 50 && WaitForSingleObject(t, 0) == WAIT_TIMEOUT; ++i) {
            Sleep(10);
            L = (i & 1) ? Lc : Lp;
            game_call();
        }
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
        int cleaned = 0;
        for (int i = mark; i < nlog; ++i)
            if (strstr(logbuf[i % 64], "DSLUA C: cleaned L=") && strstr(logbuf[i % 64], ": DsLuaTick nil")) ++cleaned;
        check(cleaned == 2, "B1: both states cleaned, each with its read-back line");
        check(logged("0 state(s) left", mark) && logged("close call and cleanup done (every state clean)", mark),
              "B1: done only when every state is clean");
        L = Lc;
        int c_nil = !strcmp(gtype("DsLuaTick"), "nil") && !strcmp(gtype("DsLuaLog"), "nil");
        L = Lp;
        int p_nil = !strcmp(gtype("DsLuaTick"), "nil") && !strcmp(gtype("DsLuaLog"), "nil");
        check(c_nil && p_nil, "B1: DsLuaTick and DsLuaLog gone from both states");
        L = keep;
    }

    /* Tester B1: if only one of two loaded states calls during the unload, the line says which one is left */
    {
        LuaState* La = newstate(); /* copy-only: visit 1 by the fallback */
        openlibs(La);
        LuaState* Lb = newstate(); /* plain globals: visit 2 */
        openlibs(Lb);
        LuaState* keep = L;
        L = La;
        loadstring_(L, "stingray = {} s3d = {EntityManager = {}}");
        pcall_real(L, 0, 0, 0);
        L = Lb;
        loadstring_(L, "stingray = {} EntityManager = {}");
        pcall_real(L, 0, 0, 0);
        ds_lua_test_reset();
        ds_lua_test_fallback_ms(0);
        ds_lua_test_chunk("DsLuaTick = function(dt, hub) end");
        check(ds_lua_init(&api, mod) == 1, "init for B1 (one left)");
        L = La;
        ds_lua_tick(0.033f, 1, pos);
        Sleep(60);
        game_call(); /* visit 1: the fallback takes La at once */
        ds_lua_tick(0.033f, 0, pos);
        Sleep(60);
        game_call(); /* hub down on La: released */
        L = Lb;
        ds_lua_tick(0.033f, 1, pos);
        Sleep(60);
        game_call(); /* visit 2: Lb */
        stats(&s);
        check(s.loads == 2, "B1: loaded into both states");
        mark = nlog;
        t = CreateThread(NULL, 0, shutdown_thread, NULL, 0, NULL);
        for (int i = 0; i < 70 && WaitForSingleObject(t, 0) == WAIT_TIMEOUT; ++i) { Sleep(10); game_call(); } /* Lb only */
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
        check(logged("NOT FINISHED in time (the close call ran); still holding our globals (the next build loads over them): L=", mark),
              "B1: the line says a state is left, not done");
        check(!logged("cleanup done", mark), "B1: no false done");
        L = La;
        check(!strcmp(gtype("DsLuaTick"), "function"), "B1: the state that never called still holds the chunk (as logged)");
        L = keep;
    }

    /* the survey's bound: 20 states pass, 16 are logged */
    {
        ds_lua_test_reset();
        ds_lua_test_chunk("DsLuaTick = function(dt, hub) end");
        check(ds_lua_init(&api, mod) == 1, "init for the survey bound");
        LuaState* keep = L;
        mark = nlog;
        for (int i = 0; i < 20; ++i) {
            L = newstate();
            openlibs(L);
            Sleep(40);
            game_call();
        }
        L = keep;
        int lines = 0;
        for (int i = mark; i < nlog; ++i)
            if (strstr(logbuf[i % 64], "DSLUA C: state ")) ++lines;
        check(lines == 16, "the survey stops at 16 states");
        ds_lua_shutdown();
    }

    /* Tester B1: two loaded states on two threads (visit 1 on a worker thread, visit 2 on this one): at the unload each
     * state is cleaned on its own thread, though only one of them is the locked thread */
    {
        LuaState* Lw = newstate(); /* visit 1, called from a worker thread: plain globals */
        openlibs(Lw);
        LuaState* Lm = newstate(); /* visit 2, called from this thread */
        openlibs(Lm);
        loadstring_(Lw, "stingray = {} EntityManager = {}");
        pcall_real(Lw, 0, 0, 0);
        loadstring_(Lm, "stingray = {} EntityManager = {}");
        pcall_real(Lm, 0, 0, 0);
        ds_lua_test_reset();
        ds_lua_test_chunk("DsLuaTick = function(dt, hub) end");
        check(ds_lua_init(&api, mod) == 1, "init for B1 (two threads)");
        ds_lua_tick(0.033f, 1, pos);
        Sleep(60);
        call_from_other_thread(Lw); /* visit 1: locked on the worker thread */
        ds_lua_tick(0.033f, 0, pos);
        Sleep(60);
        call_from_other_thread(Lw); /* hub down there: released */
        ds_lua_tick(0.033f, 1, pos);
        Sleep(60);
        game_call_on(Lm); /* visit 2: locked on this thread */
        stats(&s);
        check(s.loads == 2 && s.script_thread == GetCurrentThreadId(), "B1: loaded on two threads, locked on this one");
        mark = nlog;
        t = CreateThread(NULL, 0, shutdown_thread, NULL, 0, NULL);
        for (int i = 0; i < 50 && WaitForSingleObject(t, 0) == WAIT_TIMEOUT; ++i) {
            Sleep(10);
            if (i & 1) call_from_other_thread(Lw); else game_call_on(Lm);
        }
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
        check(logged("close call and cleanup done (every state clean)", mark), "B1: both threads' states cleaned, done");
        LuaState* keep = L;
        L = Lw;
        int w_nil = !strcmp(gtype("DsLuaTick"), "nil");
        L = keep;
        check(w_nil, "B1: the worker thread's state was cleaned on its own thread");
    }

    /* Tester N4: the failure stop while running owes one last close call (the restore point) */
    ds_lua_test_reset();
    ds_lua_test_chunk("n = 0 DsLuaTick = function(dt, hub) if hub == 1 then n = n + 1 if n > 1 then error('boom') end "
                      "else DsLuaLog('restored after the stop') end end");
    clear_tick();
    check(ds_lua_init(&api, mod) == 1, "init for N4");
    mark = nlog;
    ds_lua_tick(0.033f, 1, pos);
    for (int i = 0; i < 9; ++i) { Sleep(50); game_call(); }
    stats(&s);
    check(s.stopped == 1 && s.failures == 5 && s.running == 0, "stopped while it was running");
    check(logged("DSLUA restored after the stop", mark) && logged("the last close call after the stop ran", mark),
          "one last close call after the stop");
    stats(&s);
    uint64_t closes = s.close_calls;
    for (int i = 0; i < 3; ++i) { Sleep(50); game_call(); }
    stats(&s);
    check(s.close_calls == closes, "only one");
    ds_lua_shutdown();

    printf("ds_lua: %s (%d failures)\n", failures ? "FAIL" : "OK", failures);
    return failures ? 1 : 0;
}
