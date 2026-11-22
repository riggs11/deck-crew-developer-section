"""test_rl1.py [tree] [companion addon.lua] (its VERSION one folder up): the 0.3.0 release build's audit, from the sources (the lead's part A):
1. the dev commands off and inert: settings default 0, the shipped cfg 0; with it off CmdTick never opens the file; the companion reads
   its file only through ds_dev_commands (exported) == 1;
2. the 2 A/B test panels (x -57.5) not placed: their look and their colliders skipped;
3. the release job set: exactly these rows may run (kind O / C); every experimental row (X) defaults off; every idle row (I) only
   acts after a dev command; the companion's diagnostics (arrival survey, hubday, the exposure watch) off;
4. the log gate wired: HF_API routed through DsApi, a window at each hub build and state change, log_verbose 0 by default and in the cfg;
5. 0.3.0 everywhere: DS_VERSION, hellforge-mod.json version + description, the companion's VERSION and its JOBS line, the JOBS line;
6. open source: the companion's header says so (no obfuscation step); the cfg ships no probe on (pelican_probe / pod_log / hud_probe)."""
import json
import os
import re
import sys
root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'work')
here = os.path.dirname(os.path.abspath(__file__))
rd = lambda *p: open(os.path.join(*p), encoding='utf-8').read().replace('\r\n', '\n')
s = rd(root, 'src', 'main.c')
st = rd(root, 'src', 'ds_settings.c')
cfg = rd(root, 'dev_section.cfg')
chunk = rd(root, 'src', 'ds_lua_chunk.h')
lua_path = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, '..', 'inputs', 'companion-0.3.0', 'addon.lua')  # the companion's source (addon.lua)
lua = rd(lua_path)
ver = rd(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(lua_path))), 'VERSION')) if len(sys.argv) > 2 else rd(here, '..', 'inputs', 'companion-0.3.0', 'VERSION')
fails = 0


def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what)
    fails += not ok


def cfgval(name):
    m = re.search(r'^' + name + r'\s*=\s*(\d+)', cfg, re.M)
    return int(m.group(1)) if m else None


# 1
check('s->dev_commands = 0;' in st and cfgval('dev_commands') == 0, '1. dev_commands 0: the default and the shipped cfg')
check('if (!CMD.ready && !g_settings.dev_commands) /* 0.3.0' in s and 'CMD.ready = -1;' in s.split('if (!CMD.ready && !g_settings.dev_commands)')[1][:200],
      '1. the C command file is never opened with it off (no poll)')
check('HF_MOD_EXPORT int ds_dev_commands(void) { return g_settings.dev_commands ? 1 : 0; }' in s, '1. ds_dev_commands exported (the companion asks it)')
check("local text = dev_commands_on() and read_commands() or nil" in chunk and "ds_export('ds_dev_commands', 'int (*)(void)')" in chunk, "1. the companion's command file read only when ds_dev_commands() == 1 (no export: off)")
check('"DEVCMD off (cfg dev_commands %d)' in s and 'dev_commands %d (the command files %s; ds_dev_commands %d)' in s, '1. read back: the DEVCMD line and the RELEASE line')
# 2
check('HwTestPanel' not in s and 'test_normal' not in s and '"HUB NORMAL A/B' not in s, '2. (C2, rl1b) the A/B test panels\' code gone from main.c')
hw = rd(root, 'src', 'ds_hub_walls.h')
check('test_normal' not in hw and not re.search(r'-57\.5000f, -9[56]\.\d+f, 0\.3000f', hw), '2. (C2, rl1b) ... and their groups / boxes / ids gone from the hub walls table')
check('"riggs/dev_section/hub/community_wall"' not in hw and not re.search(r'"community_[123]"', hw), '2. (rl1b) the community wall\'s 3 placeholder plaques gone (the thank-you corner replaces them)')
for h in ('ds_regions.h', 'ds_regionmesh.h', 'ds_swamp_dress.h', 'ds_sw_floor.h', 'ds_region_walls.h'):  # rl1c: + the region walls
    check(not os.path.exists(os.path.join(root, 'src', h)), '(rl1b) DS_REGIONS 0: %s not in the source' % h)
check('#define DS_REGIONS 0' in s and '#include "ds_regions_off.h"' in s and '#include "ds_region_walls_off.h"' in s and os.path.exists(os.path.join(root, 'src', 'ds_regions_off.h')) and os.path.exists(os.path.join(root, 'src', 'ds_region_walls_off.h')), '(rl1b / rl1c) DS_REGIONS 0: main.c builds on ds_regions_off.h + ds_region_walls_off.h')
# 3
reg = s[s.index('static const DsJob kDsJobs[] = {'):]
reg = reg[:reg.index('\n};\n')]
rows = re.findall(r"""\{"([^"]*)",\s*((?:"[^"]*"\s*)+),\s*'([OXIC])',\s*(\w+),\s*"([^"]*)"\}""", reg)
on = sorted(r[0].split(' (')[0] for r in rows if r[2] in 'OC')
RELEASE_ON = sorted(['sky dome', 'sky base package', 'thank-you corner', 'regions-removed read-back', 'hub props + walls + posts', 'crew', 'ranges + targets + console',
                     "wind", 'companion Lua', 'teleporter + map + pads', 'dev-section cfg features', 'core'])
check(on == RELEASE_ON, '3. the release job set (kinds O / C) is exactly: ' + ', '.join(RELEASE_ON) + ('' if on == RELEASE_ON else ' -- got ' + ', '.join(on)))
xs = [r for r in rows if r[2] == 'X']
check(len(xs) >= 19 and all(r[3] != 'NULL' for r in xs), '3. %d experimental rows, each with its state getter (the job test checks each default off)' % len(xs))
idle = [r for r in rows if r[2] == 'I']
check(all('only after a command' in r[4] or 'while a package is asked' in r[4] for r in idle), '3. %d idle rows: each acts only after a dev command (or a package wait)' % len(idle))
check('local JOB_HUBDAY, JOB_ARRIVAL_SURVEY, JOB_EXPW = false, false, false' in chunk and 'if JOB_EXPW then expw' in chunk and 'if JOB_ARRIVAL_SURVEY then env_probe' in chunk
      and 'if JOB_HUBDAY and not hubday_night then hubday' in chunk, "3. the companion's diagnostics off: the arrival survey, hubday, the exposure watch / auto-exposure scan")
for k in ('pelican_probe', 'pod_log', 'hud_probe', 'ship_callin'):
    check(cfgval(k) in (None, 0), '3. cfg %s not on (%s)' % (k, cfgval(k)))
check('s->pod_log = 0;' in st and 's->hud_probe = 0;' in st, '3. pod_log / hud_probe default 0')
# 4
check('#undef HF_API\n#define HF_API(mod) DsApi(mod)' in s and 't.log = DsLogGated;' in s, '4. the log gate: HF_API routed through DsApi (our table, log replaced)')
check('memset(&t, 0, sizeof t);' in s and 'memcpy(&t, real, real->size < sizeof t ? real->size : sizeof t);' in s and 'InterlockedExchangePointer((PVOID volatile*)&g_lg_real' in s,
      '4. (the Tester B1) the copy bounded by the loader\'s own size, the rest zero, published with a barrier')
init = s[s.index('HF_MOD_EXPORT int hellforge_mod_init('):]
check(init.index('(void)DsApi(mod);') < init.index('LoadSettings(mod);'), '4. (the Tester B1) the copy made first in hellforge_mod_init, before any hook or the companion')
check('%ld of them exact FAIL / WARN repeats' in s and 'LOG repeated %d x in the last minute' in s, '4. (B2, rl1b) FAIL / WARN always pass: an exact repeat noted once a minute, the repeats counted in the RELEASE lines')
check(re.search(r'^regions_retail', cfg, re.M) is None, '(the Tester) the regions_retail block out of the shipped cfg')
check('    DsLogGateOpen(); /* 0.3.0: the hub build opens the log window */\n    JobsLine(mod);' in s and 'hf_on_state(mod, DsLgOnState, NULL, 0)' in s, '4. a window at each hub build and each state change')
check('s->log_verbose = 0;' in st and cfgval('log_verbose') == 0 and 'ds_lua_init(HF_API(mod), mod);' in s, "4. log_verbose 0 (default + cfg); the companion's lines through the gate too")
# 5
mj = json.loads(rd(root, 'hellforge-mod.json'))
check('#define DS_VERSION "0.3.0"' in s and mj['version'] == '0.3.0' and mj['description'].startswith('Developer Section 0.3.0') and 'Open source' in mj['description'],
      '5. 0.3.0: DS_VERSION, hellforge-mod.json version + description')
check(ver.strip() == '0.3.0' and 'JOBS (companion 0.3.0)' in chunk and '"JOBS (0.3.0, %d registered' in s, '5. the companion VERSION 0.3.0, its JOBS line, the C JOBS line')
# 6
check('Open source from 0.3.0' in lua and 'obfuscated' not in lua.split('\n', 5)[2], '6. open source: the companion source says so, no obfuscation step')
print('test_rl1: %d failure(s)' % fails)
sys.exit(1 if fails else 0)
