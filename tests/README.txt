PUBLIC-TESTS.txt -- the offline tests that match the 0.3.0rl1i source (Backend, for the R&D lead's public repo)
=============================================================================================================

The source they test: mod/proposals/backend/v0.3.0rl1i/public/ (the mod tree: src/, dev_section.cfg, hellforge-mod.json,
hellforge-data.json, LICENSE, NOTICE, CREDITS.md, README.md). It has no region tables: ds_region_walls.h / ds_regions.h / ds_regionmesh.h /
ds_swamp_dress.h / ds_sw_floor.h are gone; main.c builds on src/ds_regions_off.h + src/ds_region_walls_off.h (DS_REGIONS 0). Every test below was run
against that tree and passes.

Every path below is relative to the repo root. No test has a drive-letter default:
- the Python tests take their paths as arguments;
- the C tests read their inputs from argv;
- ds-lua's run.sh takes the toolchain from ZIG / SDK / LUA.

Placeholders used below:
  MOD   = the mod tree (here: mod/proposals/backend/v0.3.0rl1i/public)

  ZIG   = HellForge's zig.exe (tools/zig/zig.exe in a HellForge install)
  SDK   = HellForge's app/sdk folder (hellforge_mod.h)
  LUA   = the game build's lua51.dll (HellForge game/bin/lua51.dll; only ds-lua's run.sh needs it)
  T     = any scratch folder

--------------------------------------------------------------------------------------------------------------
1. The release audit (Python 3, no packages)
--------------------------------------------------------------------------------------------------------------
tests/test_rl1.py  MOD  companion-lua/src/addon.lua
    The dev commands off and inert (C + companion); the test panels' code and rows gone; the community wall's plaques gone;
    DS_REGIONS 0 (the 5 region headers absent); the exact release job set (with the thank-you corner and the sky base package);
    every experimental job off; the companion's diagnostics off; the log gate wired (the bounded HfApi copy made first in init;
    FAIL / WARN always pass, the exact repeats noted); 0.3.0 everywhere; open source.
    python tests/test_rl1.py MOD companion-lua/src/addon.lua

tests/test_cl1_jobs.py  MOD
    Every XxxTick(mod call in main.c is in the job registry, no ghost names, the experimental rows off, their gates.
    python tests/test_cl1_jobs.py MOD

tests/test_rl1i.py  MOD
    The RELEASE SDK line lists every SDK function main.c calls; the flag's node count via the SDK name or the pinned exe
    0x2047B0 (its reviewed bytes only); no count = a WARN.
    python tests/test_rl1i.py MOD

tests/test_rg0.py  MOD
    The regions stay removed: region mesh / walls off, the 16 entrance posts compiled out, the 14 gate flagpoles kept.
    python tests/test_rg0.py MOD

tests/test_rl1b_files.py  MOD  REPO
    LICENSE / NOTICE / CREDITS.md at the mod root byte-identical to REPO's; the third-party line verbatim in CREDITS.md and
    README.md; hellforge-data.json = release-0.3.0-w5e (ba8430a6) with the 3 sky units and the 8 thank-you units, no community wall / dressing, no test_normal
    unit, no panorama dome; sky_fb 0; the panoramas compiled out. REPO = the repo root.
    python tests/test_rl1b_files.py MOD .

--------------------------------------------------------------------------------------------------------------
2. C tests (zig cc, x86_64-windows-gnu; they run on Windows)
--------------------------------------------------------------------------------------------------------------
tests/test_loggate.c  (17 checks)
    The release log gate (src/ds_loggate.h) over a real hub session log stretched to 5 minutes:
    - <= 3 non-FAIL lines a system, 0 periodic lines after the first minute;
    - every DISTINCT FAIL / WARN line passes, an exact repeat noted at most once a minute;
    - every system's first line kept.
    Input: tests/inputs/rg0-run-247078f3.public.log (its drive paths scrubbed).
    ZIG cc -target x86_64-windows-gnu -std=c11 -Wall -Wshadow -Werror -I MOD/src tests/test_loggate.c -o T/test_loggate.exe
    T/test_loggate.exe tests/inputs/rg0-run-247078f3.public.log

tests/test_sky.c  (14 checks)
    The release dome, the real block of MOD/src/main.c cut out by extract_sky.py, on stubs: day by id once the dome + texture
    resolve, base_environments asked once behind the memory gate, the 10 s fallback to proc_day, cfg sky_fb, `skydome fb`.
    python tests/extract_sky.py MOD/src/main.c T/sky.inc.c
    ZIG cc -target x86_64-windows-gnu -std=c11 -Wall -Wshadow -Werror -I T tests/test_sky.c -o T/test_sky.exe
    T/test_sky.exe

tests/test_ty.c  (20 checks)
    The thank-you corner, the real block of MOD/src/main.c cut out by extract_ty.py, on stubs:
    - the 18 units at their poses with their ids, the 8 boxes, the read-back, the plaques gone;
    - the flag handed to KEEPMOVE and its loop read back running (a still flag FAILs);
    - a missing kind named; no package ever asked; the pillars our unit copy; the cfg switches ty_corner / ty_pillars / ty_flag /
      ty_flag_sm; with ty_pillars 0 (shipped) the 5 name murals and their boxes 1.0 m lower, the Arrowhead not.
    python tests/extract_ty.py MOD/src/main.c T/ty.inc.c
    ZIG cc -target x86_64-windows-gnu -std=c11 -Wall -Wshadow -Werror -I T -I MOD/src tests/test_ty.c -o T/test_ty.exe
    T/test_ty.exe

tests/test_unitdestroy.c  (6 checks)
    The UNITDESTROY wrapper (the real block of MOD/src/main.c, cut out by extract_unitdestroy.py): an alive unit passed on with its
    caller; a double / stale destroy refused (FAIL); a reused alive pointer passed on.
    python tests/extract_unitdestroy.py MOD/src/main.c T/ud.inc.c
    ZIG cc -target x86_64-windows-gnu -std=c11 -Wall -Wshadow -Werror -I T tests/test_unitdestroy.c -o T/test_unitdestroy.exe
    T/test_unitdestroy.exe

The whole DLL (the build check; with the 5 region headers absent):
    ZIG cc -target x86_64-windows-gnu -std=c11 -Wall -Wshadow -Werror -O2 -shared -I SDK -I MOD/src MOD/src/*.c -o T/dev_section.dll

--------------------------------------------------------------------------------------------------------------
3. The companion Lua (embedded in the DLL as src/ds_lua_chunk.h)
--------------------------------------------------------------------------------------------------------------
companion-lua/tests/test_addon.py
    The companion (src/addon.lua) in LuaJIT on stubs, the 0.3.0 release defaults included. Needs the Python package lupa.
    python companion-lua/tests/test_addon.py

companion-lua/ds-lua/tests/run.sh
    ds_lua.c compiles (-Werror); its unit test against the game's lua51.dll; the chunks are current and load in the game's
    LuaJIT; test_companion_chunk.py; test_ds_lua_reload. MOD/src/ds_lua_chunk.h equals ds-lua/chunk/ds_lua_chunk_companion.h with
    CRLF line ends.
    ZIG=... SDK=... LUA=... OUT=T sh companion-lua/ds-lua/tests/run.sh
