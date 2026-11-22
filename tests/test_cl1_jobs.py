"""test_cl1_jobs.py [tree]: 0.2.153cl1 + cl1a's job registry against main.c (the lead: "the line's job list must match the registered jobs"):
every tick the mod calls (a `XxxTick(mod` call outside its own definition) is named in some kDsJobs row's ticks; every name in the
registry is a real tick call; every experimental row defaults off (HLT.want 0, HBS.want 0, RGN / CH off, the three one-shot flags 0,
WE.based 0); the gates are in place; JobsLine runs at the hub build and the line prints every row."""
import os
import re
import sys
root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'work')
s = open(os.path.join(root, 'src', 'main.c'), encoding='utf-8').read().replace('\r\n', '\n')
fails = 0


def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what)
    fails += not ok


reg = s[s.index('static const DsJob kDsJobs[] = {'):]
reg = reg[:reg.index('\n};\n')]
rows = re.findall(r"""\{"([^"]*)",\s*((?:"[^"]*"\s*)+),\s*'([OXIC])',\s*(\w+),\s*"([^"]*)"\}""", reg)
named = set()
for r in rows:
    named |= set(''.join(re.findall(r'"([^"]*)"', r[1])).split())
calls = set(re.findall(r'(?<![\w>.])([A-Z]\w*Tick)\(mod\b', s))
defs = set(re.findall(r'^static \w+\s+([A-Z]\w*Tick)\(HfMod\*', s, re.M))
called = calls - {'NeedTick'}  # NeedTick(mod, bit) takes a game-thread slot: a helper, not a job
st = open(os.path.join(root, 'src', 'ds_settings.c'), encoding='utf-8').read()
check('s->pod_log = 0;' in st and 's->hud_probe = 0;' in st and 's->pelican_probe = 0;' in st and 's->ship_callin = 0;' in st, 'the cfg probes default 0: pod_log, hud_probe, pelican_probe, ship_callin')
check('if (!g_job_seed) return; /* 0.2.153cl1' in s, 'SeedTick gated (jobs seed on)')
check(len(rows) >= 20, '%d registry rows parsed' % len(rows))
missing = sorted(called - named)
check(not missing, 'every tick call is in the registry' + (': missing ' + ' '.join(missing) if missing else ' (%d ticks)' % len(called)))
ghost = sorted(named - called)
check(not ghost, 'every registry tick is a real tick call' + (': not called ' + ' '.join(ghost) if ghost else ''))
check(all(r[3] != 'NULL' for r in rows if r[2] == 'X'), 'every experimental row has a state getter')
check('} HLT = {0, 0, ' in s, 'hublight: want 0 by default')
check('} HBS = {0, 0, 0, 1.0f};' in s, 'day base: want 0 by default')
check('if (!HLT.want) return; /* 0.2.153cl1' in s, 'HlTick: no scan / write / hold without want')
check(re.search(r'static int g_job_skypkg, g_job_sdkaudit, g_job_survey, g_job_seed;', s) is not None and not re.search(r'g_job_(skypkg|sdkaudit|survey|seed)\s*=\s*1', s), 'the one-shot flags: zero by default, never set to 1 in code')
check('if (done || !g_job_sdkaudit) return;' in s, 'SdkAudit gated')
check('SV.done || !g_job_survey ||' in s, 'SurveyTick gated')
check(s.count('(g_job_skypkg || i == sizeof sky / sizeof sky[0] - 1)') == 2 and 'effects_mission' in s[s.index('static void PkSkyAsk(HfMod* mod)\n'):][:3000].split('};')[0], 'sky packages: only the last row (effects_mission, the wind) unless jobs skypkg on')
m = re.search(r'RgnAuto\(mod\);[^\n]*\n(\s*DsLogGateOpen\(\);[^\n]*\n)?\s*JobsLine\(mod\);', s)  # 0.3.0: the log window opens first
check(m is not None, 'JobsLine at the hub build, after RgnAuto')
for k, v in (('RGN', 'off'), ('CH', 'off')):
    mm = re.search(r'\} ' + k + r' = \{([^}]*)\}', s)
    check(mm is not None and mm.group(1).strip().startswith('1'), '%s.off = 1 by default (sk1)' % k)
check(re.search(r'\} WE(\s*=\s*\{0[^}]*\})?;', s) is not None, 'WE (wenv): zero-initialised (based 0)')
check('if (!strcmp(cmd, "jobs")) { JobsCommand(mod, id, args); return 1; }' in s, '`jobs` command dispatched')
# the line: simulate it (every row printed, its state, with the defaults)
line = []
for r in rows:
    st = {'X': 'off', 'O': 'ON', 'I': 'idle', 'C': 'core'}[r[2]]
    line.append('%s: %s (%s)' % (r[0], st, r[4]))
t = '; '.join(line)
check(all(len(x) < 299 for x in line), 'each job fits the 300-byte item buffer (longest %d)' % max(len(x) for x in line))
print('     the JOBS lines at the defaults (%d bytes, split under 900):' % len(t))
for x in line: print('       ' + x)
check(sum(r[2] == 'X' for r in rows) >= 13, '%d experimental rows, all off at the defaults' % sum(r[2] == 'X' for r in rows))
check('if (g_job_keyprobe && KY.lines < KEY_PROBE_LINES)' in s, 'cl1a: the KEYS probe gated (the eating not)')
check('WA.tree_done = !g_job_windtree ? 1 :' in s, 'cl1a: WINDTREE not started at the hub build unless jobs windtree on')
check('static int g_job_windtree, g_job_keyprobe;' in s and not re.search(r'g_job_(windtree|keyprobe)\s*=\s*1', s), 'cl1a: windtree / keyprobe flags 0, never set to 1 in code')
ch = open(os.path.join(root, 'src', 'ds_lua_chunk.h'), encoding='utf-8').read()
check('JOBS (companion 0.3.0)' in ch and 'expw = {t = 0, next = 2, samples = 0}' in ch and 'AUTOEXP SUSPECT' in ch and 'set_property' not in ch.split('local function expw_scan')[1].split('local function hd_find')[0], 'cl1a: the chunk is companion 0.3.0, its exposure watch writes nothing')
print('test_cl1_jobs: %d failure(s)' % fails)
sys.exit(1 if fails else 0)
