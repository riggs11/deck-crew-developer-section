"""test_rg0.py [tree]: 0.2.153rg0's defaults and data, from the sources (Riggs dropped the regions):
the region mesh path off (SW = {.off = 1}), the region walls' spawn and check behind g_rg_walls (never set to 1 in code), the 16
entrance posts + their 32 boxes compiled out (DS_RW1A_POSTS 0) while the 14 hub gate flagpoles stay, no chain-box row pointing at a
moved chain row, the read-back wired once into the tick and the leave, the job rows reading off (rg0)."""
import os
import re
import sys
root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'work')
s = open(os.path.join(root, 'src', 'main.c'), encoding='utf-8').read().replace('\r\n', '\n')
hw = open(os.path.join(root, 'src', 'ds_hub_walls.h'), encoding='utf-8').read().replace('\r\n', '\n')
fails = 0


def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what)
    fails += not ok


check('} SW = {.off = 1};' in s, 'the region mesh / boxes / dressing / floor cut: SW.off 1 by default')
check(s.count('if (DS_RW_PIECES && DS_F2K_SHAPE == 2 && g_rg_walls)') == 2 and not re.search(r'g_rg_walls\s*=\s*1', s), 'the region walls: spawn and check behind g_rg_walls (0, never set to 1 in code)')
check('#define DS_RW1A_POSTS 0' in hw, 'DS_RW1A_POSTS 0')
# the active rows (outside #if DS_RW1A_POSTS)
active, inside = [], False
for ln in hw.split('\n'):
    if ln.startswith('#if DS_RW1A_POSTS'):
        inside = True
        continue
    if inside and ln.startswith('#endif'):
        inside = False
        continue
    if not inside:
        active.append(ln)
act = '\n'.join(active)
rw = lambda t: sum(1 for l in t.split(chr(10)) if l.strip().startswith('{') and '0.2.153rw1a' in l)
check(rw(act) == 0 and rw(hw) == 48, 'the 48 rw1a rows (16 posts, 32 boxes) all inside #if DS_RW1A_POSTS')
ch = act[act.index('static const DsHwChain kDsHwChains'):]
ch = ch[:ch.index('\n};')]
rows = [l for l in ch.split('\n') if l.strip().startswith('{0x')]
poles = [l for l in rows if '0x71543CB6A38C7BC3ULL' in l]
check(len(poles) == 14, 'the hub gate flagpoles still active: %d (14)' % len(poles))
full = hw[hw.index('static const DsHwChain kDsHwChains'):]
full_rows = [l for l in full[:full.index('\n};')].split('\n') if l.strip().startswith('{0x')]
first_post = next(i for i, l in enumerate(full_rows) if '0.2.153rw1a' in l)
box_rows = [int(x) for x in re.findall(r'-?\d+', hw[hw.index('kDsHwChainBoxRow[DS_HW_CHAIN_BOXES] = {'):].split('};')[0].split('=', 1)[1])]
check(max(box_rows) < first_post, 'no chain box points at a chain row the cut moves (max %d < the first post row %d)' % (max(box_rows), first_post))
sol = act[act.index('static const DsHwBox kDsHwSolids[] = {'):]
nsol = sum(1 for l in sol[:sol.index('\n};')].split('\n') if l.strip().startswith('{'))
check(nsol == 65 + 161 + 6, 'kDsHwSolids active rows = DS_HW_SOLIDS (65 + 161 + 6 = %d)' % nsol)
check(s.count('Rg0Tick(mod, dt);') == 1 and s.count('Rg0Leave();') == 1, 'the read-back: once in the tick, reset on leaving')
for name in ('region mesh / boxes / dressing / SE floor cut', 'region walls (88 panels + colliders)', 'region entrance posts (16; the 14 gate flagpoles stay)', 'entrance signs / road arrows', 'regions build', 'test chart'):
    m = re.search(r'\{"' + re.escape(name) + r'[^"]*", "[^"]*", \'X\', \w+, "rg0"\}', s)
    check(m is not None, 'job row "%s": experimental, off, (rg0)' % name)
check('the region walls and the entrance posts are OFF (rg0)' in s, 'the regions line says the walls and posts are off')
print('test_rg0: %d failure(s)' % fails)
sys.exit(1 if fails else 0)
