"""test_rl1b_files.py [tree] [repo root]: the release's mod-root files and data (0.3.0rl1b): LICENSE / NOTICE byte-identical to the repo root's,
CREDITS.md = the repo root's (with the third-party section), the lead's third-party line verbatim in CREDITS.md and README.md,
hellforge-data.json = release-0.3.0-w3 (2421b726) carrying the three sky units, the cfg's sky_fb 0, no panorama row compiled in."""
import hashlib
import os
import re
import sys
root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'work')
repo = sys.argv[2] if len(sys.argv) > 2 else os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', '..'))  # the repo root (LICENSE / NOTICE / CREDITS.md)
md5 = lambda p: hashlib.md5(open(p, 'rb').read()).hexdigest()
LINE = "Contains assets from KitBash3D (Military Outpost) and GT Grid (Armada), used under Riggs' licences; these assets aren't covered by the Developer Section License and may not be extracted or reused."
fails = 0


def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what)
    fails += not ok


for f in ('LICENSE', 'NOTICE', 'CREDITS.md'):
    check(md5(os.path.join(root, f)) == md5(os.path.join(repo, f)), '%s at the mod root = the repo root\'s' % f)
cr = open(os.path.join(root, 'CREDITS.md'), encoding='utf-8').read()
check('## Third-party assets' in cr and LINE in cr, 'CREDITS.md: the Third-party assets section, the line verbatim')
rd = open(os.path.join(root, 'README.md'), encoding='utf-8').read()
check(LINE in rd and 'Riggs' in rd and 'Deck Crew Modding Team' in rd and 'https://github.com/riggs11/deck-crew-developer-section' in rd, 'README.md: the line verbatim + the three NOTICE credits')
data = open(os.path.join(root, 'hellforge-data.json'), encoding='utf-8').read()
check(md5(os.path.join(root, 'hellforge-data.json')).startswith('ba8430a6'), 'hellforge-data.json = release-0.3.0-w5e (ba8430a6: the rebuilt corner glb, the flag fix, no community_dressing)')
check('riggs/dev_section/hub/community_dressing"' not in data, 'no community_dressing unit in the data (rl1g stops placing it)')
check('riggs/dev_section/hub/community_wall"' not in data and 'm_community_' not in data, 'no community wall unit / materials in the data (w5b)')
for u in ('mural_arrowhead', 'mural_hellforge', 'mural_deckcrew', 'mural_hd2community', 'mural_contentcreators', 'mural_arsenal', 'plinth', 'flag_turkey'):
    check('"name": "riggs/dev_section/hub/thankyou/%s"' % u in data, 'the data has the thank-you unit %s' % u)
check('test_normal' not in data, 'no test_normal unit in the data (C2)')
for u in ('sky_dome_day', 'sky_dome_proc_day', 'sky_dome_proc_day_dim'):
    check('riggs/dev_section/sky/%s"' % u in data, 'the data has riggs/dev_section/sky/%s' % u)
check(not re.search(r'"name": "riggs/dev_section/sky/sky_dome_(1800|900|n_glacier|ne_tundra|e_forest|se_swamp|s_jungle|sw_magma|w_dunes|nw_city|dusk|overcast|night)', data), 'no panorama / w1 dome unit in the data (the release domes reuse the sky_dome_1800.glb mesh)')
cfg = open(os.path.join(root, 'dev_section.cfg'), encoding='utf-8').read()
check(re.search(r'^sky_fb = 0$', cfg, re.M) is not None, 'cfg sky_fb = 0 (the day sky by id)')
s = open(os.path.join(root, 'src', 'main.c'), encoding='utf-8').read()
check('#define DS_SK_PANORAMAS 0' in s and s.index('#if DS_SK_PANORAMAS') < s.index('"n_glacier"'), 'the panorama rows behind DS_SK_PANORAMAS 0')
print('test_rl1b_files: %d failure(s)' % fails)
sys.exit(1 if fails else 0)
