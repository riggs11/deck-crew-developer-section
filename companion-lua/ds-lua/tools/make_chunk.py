"""Makes ds_lua_chunk.h (static const char DS_LUA_CHUNK[]) from a Lua chunk. Strips full-line comments, blank lines and
indentation; a release later swaps this for game-LuaJIT bytecode (string.dump in the game's own lua51.dll), so nothing
readable ships. Usage: python make_chunk.py <chunk.lua> <out.h>"""
import sys


def strip(text):
    out = []
    for line in text.splitlines():
        s = line.strip()
        if not s or s.startswith('--'):
            continue
        out.append(s)
    return '\n'.join(out) + '\n'


def c_string(text):
    parts = []
    for line in text.splitlines(True):
        esc = line.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
        parts.append('    "%s"' % esc)
    return '\n'.join(parts)


def main(src, dst):
    body = strip(open(src, encoding='utf-8').read())
    with open(dst, 'w', encoding='utf-8', newline='\n') as f:
        f.write('/* made by tools/make_chunk.py from %s: do not edit */\n#pragma once\n' % src.replace('\\', '/').rsplit('/', 1)[-1])
        f.write('static const char DS_LUA_CHUNK[] =\n%s;\n' % c_string(body))
    print('%s: %d bytes of Lua' % (dst, len(body)))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
