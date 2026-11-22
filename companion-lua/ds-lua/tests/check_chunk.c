/* Loads a stripped chunk header's Lua into the game's own lua51.dll (luaL_loadbuffer only, nothing runs): the syntax
 * check for what dev-section embeds. Build with -DCHUNK_H="<header>". argv[1] = the lua51.dll path. */
#include <stdio.h>
#include <windows.h>
#include CHUNK_H

int main(int argc, char** argv)
{
    HMODULE lua = LoadLibraryA(argc > 1 ? argv[1] : "lua51.dll");
    if (!lua) { printf("FAIL: lua51.dll did not load\n"); return 1; }
    void* (*newstate)(void);
    int (*loadbuffer)(void*, const char*, size_t, const char*);
    const char* (*tolstring)(void*, int, size_t*);
    *(FARPROC*)&newstate = GetProcAddress(lua, "luaL_newstate");
    *(FARPROC*)&loadbuffer = GetProcAddress(lua, "luaL_loadbuffer");
    *(FARPROC*)&tolstring = GetProcAddress(lua, "lua_tolstring");
    void* L = newstate();
    if (loadbuffer(L, DS_LUA_CHUNK, sizeof DS_LUA_CHUNK - 1, "=dev_section")) {
        printf("FAIL: the chunk does not load in the game's LuaJIT: %s\n", tolstring(L, -1, NULL));
        return 1;
    }
    printf("chunk OK in the game's LuaJIT (%zu bytes)\n", sizeof DS_LUA_CHUNK - 1);
    return 0;
}
