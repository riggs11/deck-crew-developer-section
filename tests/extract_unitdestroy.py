"""extract_unitdestroy.py <main.c> <out.inc.c>: the UNITDESTROY block of main.c (its banner to its macro), for tests/test_unitdestroy.c"""
import sys
s = open(sys.argv[1], encoding='utf-8').read().replace('\r\n', '\n')
a = s.index('/* ---- 0.3.0rl1d UNITDESTROY')
b = s.index('#define hf_fn_WorldDestroyUnit(m) DsDestroyFn(m)')
b = s.index('\n', b) + 1
open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(s[a:b])
print('unitdestroy block: %d lines' % s[a:b].count('\n'))
