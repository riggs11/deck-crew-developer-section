/* ds_lua: dev-section's own Lua, run inside the game's Lua state (Coder, 2026-11-22; MERGE.md route B).
 *
 * The game's Lua is LuaJIT in bin/lua51.dll, which exports the Lua C API by name; the game calls lua_pcall for every
 * script callback. ds_lua hooks that export (hf->hook) and, about 30 times a second on the game's script thread, loads
 * the embedded chunk (ds_lua_chunk.h) into that state once and calls its global DsLuaTick(dt, hub, x, y, z). The
 * technique is Riggs' own (Transport Helicopters src/seat_lua.h, CONFIRMED in game). No game file is taken over, no
 * third-party loader is needed.
 *
 * Three calls from main.c (Backend's patch adds only these and the build line):
 *   ds_lua_init(hf, mod)            from hellforge_mod_init: hooks lua_pcall. 1 on, 0 off (the log says why).
 *   ds_lua_tick(dt, hub, pos)       every dev-section tick, any thread: hub = 1 while the hub is up (ds_hub_active),
 *                                   pos = the local player's position (x, y, z) or NULL. Only stores the values; the
 *                                   Lua runs on the script thread from the hook.
 *   ds_lua_shutdown()               from hellforge_mod_unload: one close call (hub = 0) on the script thread if the Lua
 *                                   is running, then the hook comes out of the chain.
 *
 * The Lua sees DsLuaLog(text) (a line in dev-section's log, prefixed "DSLUA ") and is called with hub = 0 exactly once
 * after the hub goes down, so it restores on the script thread; it is not called again until the hub is back up.
 * Five failures (a chunk that does not load, a tick that errors) stop it for the session, with a read-back line. */
#pragma once
#include <stdint.h>
#include "hellforge_mod.h"

int ds_lua_init(const HfApi* hf, HfMod* mod);
void ds_lua_tick(float dt, int hub, const float* pos);
void ds_lua_shutdown(void);

/* For the offline test only: counters and state, read under the same lock as the inputs. */
typedef struct DsLuaStats
{
    uint64_t detour_calls, ticks, close_calls;
    uint32_t loads, failures, stopped, running, hooked;
    unsigned long script_thread;
} DsLuaStats;
void ds_lua_stats(DsLuaStats* out);
