"""extract_sky.py <main.c> <out.inc.c>: the sky dome block of main.c (from its banner to the job registry's), for tests/test_sky.c"""
import sys
s = open(sys.argv[1], encoding='utf-8').read().replace('\r\n', '\n')
a = s.index('/* ---- 0.2.153sk2 / sk3 THE HUB SKY DOME')
b = s.index('/* ---- 0.2.153cl1 THE BACKGROUND JOBS')
open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(s[a:b])
print('sky block: %d lines' % s[a:b].count('\n'))
