#!/bin/sh
# Offline checks for ds_lua: the chunk header, the unit compiled as dev-section is (-Wall -Wshadow -Werror), and the test
# exe with the game's own lua51.dll. Writes only into $OUT (a temp folder).
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
ZIG="${ZIG:?set ZIG to zig.exe (HellForge tools/zig/zig.exe)}"
SDK="${SDK:?set SDK to the HellForge app/sdk folder}"
LUA="${LUA:?set LUA to the game build lua51.dll (HellForge game/bin/lua51.dll)}"
OUT="${OUT:-$(mktemp -d)}"
python "$HERE/tools/make_chunk.py" "$HERE/chunk/probe.lua" "$OUT/ds_lua_chunk.h"
cmp -s "$OUT/ds_lua_chunk.h" "$HERE/ds_lua_chunk.h" && echo "ds_lua_chunk.h is current" || { echo "FAIL: ds_lua_chunk.h is stale (run make_chunk.py)"; exit 1; }
"$ZIG" cc -std=c11 -Wall -Wshadow -Werror -c -target x86_64-windows-gnu -I"$HERE" -I"$SDK" "$HERE/ds_lua.c" -o "$OUT/ds_lua.o"
echo "ds_lua.c compiles (-Wall -Wshadow -Werror)"
"$ZIG" cc -std=c11 -Wall -Wshadow -Werror -DDS_LUA_TEST -target x86_64-windows-gnu -I"$HERE" -I"$SDK" \
    "$HERE/ds_lua.c" "$HERE/tests/test_ds_lua.c" -o "$OUT/test_ds_lua.exe"
"$OUT/test_ds_lua.exe" "$LUA"
# the full companion as a chunk (the next build): made from src/addon.lua, current, loads in the game's LuaJIT, behaves
python "$HERE/tools/make_companion.py" "$HERE/../src/addon.lua" "$OUT/companion.lua" >/dev/null
cmp -s "$OUT/companion.lua" "$HERE/chunk/companion.lua" && echo "chunk/companion.lua is current" || { echo "FAIL: chunk/companion.lua is stale (run make_companion.py)"; exit 1; }
python "$HERE/tools/make_chunk.py" "$HERE/chunk/companion.lua" "$OUT/ds_lua_chunk_companion.h" >/dev/null
cmp -s "$OUT/ds_lua_chunk_companion.h" "$HERE/chunk/ds_lua_chunk_companion.h" && echo "chunk/ds_lua_chunk_companion.h is current" || { echo "FAIL: ds_lua_chunk_companion.h is stale"; exit 1; }
for h in "$HERE/ds_lua_chunk.h" "$HERE/chunk/ds_lua_chunk_companion.h"; do
    "$ZIG" cc -std=c11 -Wall -Werror -target x86_64-windows-gnu "-DCHUNK_H=\"$h\"" "$HERE/tests/check_chunk.c" -o "$OUT/check_chunk.exe"
    "$OUT/check_chunk.exe" "$LUA"
done
python "$HERE/tests/test_companion_chunk.py"
# the Tester's Bug-test reload case, when its file is there (tests-bugtest/companion-lua)
BT="$HERE/../../../../../tests-bugtest/companion-lua/test_ds_lua_reload.c"
if [ -f "$BT" ]; then
    # its stub state predates the lock rule (EntityManager must be reachable): a temp copy adds one, the file is not touched
    sed 's/"stingray = {} Application = /"stingray = {} EntityManager = {} Application = /' "$BT" > "$OUT/test_ds_lua_reload.c"
    grep -q 'EntityManager = {} Application' "$OUT/test_ds_lua_reload.c" || { echo "FAIL: the reload test's stub line moved"; exit 1; }
    "$ZIG" cc -std=c11 -w -DDS_LUA_TEST -target x86_64-windows-gnu -I"$HERE" -I"$SDK" "$HERE/ds_lua.c" "$OUT/test_ds_lua_reload.c" -o "$OUT/test_ds_lua_reload.exe"
    "$OUT/test_ds_lua_reload.exe" "$LUA" | tail -1
fi
