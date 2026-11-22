"""test_rl1i.py [tree]: the RELEASE SDK line lists every SDK function main.c calls (hf_fn_<name>), and runs at each hub build; the
flag node count has its pinned-exe route and its WARN when unavailable."""
import os, re, sys
root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'work')
s = open(os.path.join(root, 'src', 'main.c'), encoding='utf-8').read().replace(chr(13), '')
fails = 0
def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what)
    fails += not ok
used = set(re.findall(r'\bhf_fn_([A-Za-z0-9_]+)\(', s))
m = re.search(r'kDsSdkUsed\[\] = \{[^\n]*\n([^\n]*)\};', s)
listed = set(re.findall(r'"([A-Za-z0-9_]+)"', m.group(1))) if m else set()
check(m is not None and used == listed, 'the RELEASE SDK list = every hf_fn_ name in main.c (%d)' % len(used))
check('    RlSdkLine(mod); /* 0.3.0rl1i */' in s and 'RELEASE SDK: %d of %d functions this build uses resolve' in s, 'the RELEASE SDK line at each hub build')
check('#define TY_NSG_PIN "48 83 EC 28 E8 07 91 E9 FF 48 8B C8 48 8B 10 FF 92 E8 00 00 00 8B 40 10 48 83 C4 28 C3"' in s and 'hf->code_matches(exe + TY_NSG_RVA, TY_NSG_PIN)' in s, 'the node count: the pinned exe 0x2047B0 only on its reviewed bytes')
check('not checked (node count unavailable: %s) -> WARN' in s, 'no count: a WARN, not a FAIL')
print('test_rl1i: %d failure(s)' % fails)
sys.exit(1 if fails else 0)
