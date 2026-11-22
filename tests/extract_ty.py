"""extract_ty.py <main.c> <out.inc.c>: the thank-you corner's block of main.c (from its banner to TyLeave), for tests/test_ty.c"""
import sys
s = open(sys.argv[1], encoding='utf-8').read().replace('\r\n', '\n')
a = s.index('/* ---- 0.3.0rl1b THE THANK-YOU CORNER')
b = s.index('static void TyLeave(void) { memset(&TY, 0, sizeof TY); }')
b = s.index('\n', b) + 1
open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(s[a:b])
print('thank-you block: %d lines' % s[a:b].count('\n'))
