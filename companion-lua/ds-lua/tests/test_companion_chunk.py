"""The companion as a ds_lua chunk (chunk/companion.lua, stripped as make_chunk.py embeds it), driven as ds_lua.c drives
it: DsLuaTick(dt, hub, x, y, z) about 30 times a second while the hub is up, one close call with hub = 0, DsLuaLog for
the lines. Stubs are the companion test's (tests/test_addon.py). Checks: no HD2Runtime needed; the lines arrive once,
without a doubled prefix; the arrival record; a step and its 1 s read-back on the tick clock; an envset through
ds_pkg_ready with its fade and read-backs; the close call clears the sky and restores on the spot (reason hub down);
pending read-backs are dropped; the next hub-up records a fresh baseline. Run: python test_companion_chunk.py"""
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tests'))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import test_addon  # noqa: E402  (the stubs)
import make_chunk  # noqa: E402

lupa = test_addon.lupa
CHUNK = os.environ.get('DS_CHUNK') or os.path.join(HERE, '..', 'chunk', 'companion.lua')
failures = 0


def check(cond, what):
    global failures
    if not cond:
        failures += 1
        print('FAIL:', what)


def main():
    tmp = tempfile.mkdtemp(prefix='dschunk-')
    os.environ['TEMP'] = tmp
    cmd = os.path.join(tmp, 'dev-section-lua-cmd.txt')
    lua = lupa.LuaRuntime(unpack_returned_tuples=True)
    lua.execute(test_addon.STUBS)
    # no HD2Runtime at all: the chunk must not need it
    lua.execute("package.loaded['mods/skyeshade/hd2runtime'] = nil; package.preload['mods/skyeshade/hd2runtime'] = "
                "function() error('HD2Runtime was required') end")
    lua.execute("loaded_dll = true; DsLuaLog = function(s) logs[#logs + 1] = s end")
    # the wind field: VectorField effects summed at every point; evaluate gives the field's value
    lua.execute(r"""
wind_fx, wind_next, wind_changes, wind_removed = {}, 1, 0, 0
local vf = {name = 'wind'}
World.vector_field = function(w, name) if name == 'wind' then return vf end return nil end
VectorField = {
  add = function(f, effect, params, settings) local id = wind_next wind_next = wind_next + 1
    wind_fx[id] = {effect = effect, v = params.velocity} return id end,
  change = function(f, id, effect, params, settings) if not wind_fx[id] then error('no effect ' .. id) end
    wind_fx[id].v = params.velocity wind_changes = wind_changes + 1 end,
  remove = function(f, id) wind_fx[id] = nil wind_removed = wind_removed + 1 end,
  evaluate = function(f, p) local x, y, z = 0, 0, 0
    for _, e in pairs(wind_fx) do x, y, z = x + e.v[1], y + e.v[2], z + e.v[3] end return Vector3(x, y, z) end,
}
""")
    body = make_chunk.strip(open(CHUNK, encoding='utf-8').read())
    lua.execute(body)
    g = lua.globals()
    mark = [0]

    def L():
        t = g.logs
        return [t[i] for i in range(1, len(t) + 1)]

    def new():
        return L()[mark[0]:]

    def tick(seconds, hub=1, dt=1 / 30):
        mark[0] = len(L())
        n = max(1, int(round(seconds / dt))) if dt > 0 else 1
        for _ in range(n):
            g.DsLuaTick(dt, hub, 0, 0, 0)
        return new()

    def send(text, seconds=0.6):
        with open(cmd, 'w') as f:
            f.write(text)
        return tick(seconds)

    def has(lines, *parts):
        return any(all(p in s for p in parts) for s in lines)

    check(L() == [], 'nothing logged at load')
    out = tick(0.6)
    check(has(out, 'on: dev_section.dll is loaded'), 'on line: ' + repr(out[:2]))
    check(not any(s.startswith('DSLUA') for s in L()), 'no doubled DSLUA prefix (ds_lua adds it)')
    check(has(out, 'gate: ds_hub_active() from dev_section.dll'), 'gate line')
    # 0.1.10 (0.2.153cl1): no arrival survey, no hubday by default; one JOBS line says so (a step records its baseline on demand)
    check(not has(out, 'ENV ship arrival') and not has(out, 'HUBDAY'), 'cl1: no arrival record, no hubday: ' + repr(out))
    check(has(out, 'JOBS (companion 0.3.0): wind: ON', 'hubday: off', 'arrival ENV / prop survey: off'), 'cl1: the JOBS line: ' + repr(out))
    # the wind is on by default (Riggs): once effects_mission is resident, from the west at speed 4, gusts on
    out = tick(1.5)
    check(has(out, 'WIND default: effects_mission resident') and
          has(out, 'WIND on: direction (1.00 0.00), speed 4.000, gust +0.600', '-> OK'), 'the default wind starts: ' + repr(out))
    check(sum('WIND default: waiting' in s_ for s_ in L()) <= 1, 'the wait is said once at most')

    out = send('sky 0.5')
    check(has(out, 'ENV baseline: instance 1', 'exposure=1.000') and has(out, '(the baseline: 1 of 1'), 'the baseline recorded by the first step: ' + repr(out))
    check(has(out, 'SKY x0.5: skydome_intensity', '-> OK'), 'a step runs: ' + repr(out))
    out = tick(1.2)
    check(has(out, 'SKY x0.5: skydome_intensity 1 s later reads 1.000 -> held'), 'its 1 s read-back on the tick clock')

    g.pkg_export = True
    out = send('envset gloom', seconds=1.0)
    check(has(out, 'via ds_pkg_ready') and has(out, 'ENVSET gloom: spawned entity'), 'envset through ds_pkg_ready: ' + repr(out))
    out = tick(2.5)
    check(has(out, 'ENVSET gloom faded in: instance 1 opacity 1.000 (asked 1.000)', '-> OK'), 'the fade on the tick clock')
    out = tick(1.2)
    check(has(out, 'ENVSET gloom 1 s later', 'held'), '1 s read-back')

    # the close call: the hub went down (ds_hub_active 0), one DsLuaTick with hub = 0
    g.hub_value = 0
    out = tick(0.0, hub=0, dt=0.0)
    check(has(out, 'gate closed (hub down: ds_hub_active 0)'), 'the close call closes the gate at once: ' + repr(out))
    check(has(out, 'ENVCLEAR gloom (hub down: ds_hub_active 0)', '-> OK'), 'sky cleared on the close call')
    check(has(out, 'restore (hub down: ds_hub_active 0): 1 of 1 values back'), 'environment restored on the close call')
    check(g.props[11].skydome_intensity == 2.0, 'the value is back')
    # the 30 s read-back of the sky that is gone never fires
    g.hub_value = 1
    out = tick(31)
    check(not any('30 s later' in s for s in out), 'pending read-backs dropped at the close call')
    check(not has(out, 'ENV ship arrival') and has(out, 'JOBS (companion 0.3.0)'), 'cl1: the next hub up: no survey, the JOBS line again')

    # a step right before the close call: its 1 s read-back must not fire into the next visit
    out = send('sky 3', seconds=0.6)  # read within 0.5 s; its 1 s read-back is still pending
    check(has(out, 'SKY x3: skydome_intensity', '-> OK'), 'a step just before the close call')
    out = tick(0.0, hub=0, dt=0.0)
    out = tick(1.5)
    check(not any('SKY x3' in s and '1 s later' in s for s in out), 'a step read-back is dropped at the close call')
    # an older dev_section.dll without ds_hub_active: the shim's game_state alone closes the gate
    g.has_export = False
    tick(0.6)
    out = tick(0.0, hub=0, dt=0.0)
    check(has(out, 'gate closed (left the ship)'), 'no export: the close call still closes the gate: ' + repr(out))
    g.has_export = True

    # the embedded marker, and the old companion pack in the same state (Lead: both would fight)
    check(g.__ds_lua_embedded is True, 'the embedded companion marks itself in _G')
    out = tick(11)
    check(not any('old companion pack' in s for s in out), 'no warning without the pack')
    lua.execute("package.loaded['mods/riggs/dev_section_lua'] = true")
    out = tick(10.5)
    warn = [s for s in out if 'the old companion pack is also running (mods/riggs/dev_section_lua): remove it' in s]
    check(len(warn) == 1, 'one warning per 10 s with the pack loaded: ' + repr(warn))
    out = tick(20.5)
    check(sum('old companion pack' in s for s in out) == 2, 'and again every 10 s')

    # ---- the hub wind (0.1.5) ----
    g.pkg_export = True
    g.pkg_code['7ed1f941859987b4'] = -2
    out = send('wind 0.8 0.6 5')
    check(has(out, 'WIND: FAIL (package 7ed1f941859987b4 not there via ds_pkg_ready', 'pkgload 7ed1f941859987b4 first'),
          'wind needs effects_mission loaded first: ' + repr(out))
    g.pkg_code['7ed1f941859987b4'] = None
    tick(1.0)  # the package reads 0 then 1 in the stub: resident by now
    out = send('wind 0.8 0.6 5')
    if not has(out, 'WIND on'):
        out = send('wind 0.8 0.6 5')
    check(has(out, 'WIND off (replaced)') and has(out, 'WIND on: direction (0.80 0.60), speed 5.000, gust +0.600', 'VectorField.add -> id',
              'at the player (4.00 3.00 0.00) -> OK'), 'wind on with its read-back: ' + repr(out))
    c0 = g.wind_changes
    out = tick(12)
    check(g.wind_changes - c0 >= 100, 'the gust curve changes the field ~10 times a second')
    check(has(out, 'WIND', 'factor', '-> held'), 'a held line from the 1 s read-back: ' + repr(out[-3:]))
    v = lua.eval('(function() for _, e in pairs(wind_fx) do return e.v end end)()')
    sp = (v[1] ** 2 + v[2] ** 2) ** 0.5
    check(0.4 * 5 * 0.99 <= sp <= 5 * 1.6 * 1.01, 'the speed stays within the curve (0.4..1.0 x (1 + gust))')
    # the effect lost behind our back: the next change fails and the wind is taken off
    lua.execute('wind_fx = {}')
    out = tick(1.5)
    check(has(out, 'VectorField.change failed') and has(out, 'WIND off (change failed)'), 'a lost effect is taken off: ' + repr(out))
    out = send('wind 1 0 3 0')
    check(has(out, 'WIND on: direction (1.00 0.00), speed 3.000'), 'wind again, no gust')
    out = send('wind off')
    check(has(out, 'WIND off (asked): VectorField.remove(', 'zero (gone)'), 'wind off with its read-back: ' + repr(out))
    out = send('wind off')
    check(has(out, 'WIND: nothing is on'), 'wind off twice')
    send('wind 0 1 4')
    g.hub_value = 0
    out = tick(0.0, hub=0, dt=0.0)
    check(has(out, 'WIND off (hub down: ds_hub_active 0)', 'zero (gone)'), 'the close call takes the wind off: ' + repr(out))
    g.hub_value = 1
    out = send('cwind off')
    check(out == [] or not any('cwind' in x for x in out), 'cwind (the C side) is left alone, no unknown-command line')
    out = send('wind 1 1')
    check(has(out, 'wind: give dx dy speed [gust]'), 'wind usage')

    # the default again at the next hub visit, unless a command took over; a missing package is a plain FAIL after 90 s
    out = tick(2.0)
    check(sum('WIND default: effects_mission resident' in x for x in L()) >= 2, 'the default wind starts again on the next visit')
    send('wind off')
    out = tick(3.0)
    check(not any('WIND on' in s_ for s_ in out), 'wind off keeps it off for the visit')
    g.hub_value = 0
    tick(0.0, hub=0, dt=0.0)
    g.hub_value = 1
    lua.execute("pkg_never['7ed1f941859987b4'] = true pkg_ready_calls['7ed1f941859987b4'] = nil")
    # wind off while the default still waits for its package: it must not start later in this visit
    tick(1.0)
    send('wind off')
    lua.execute("pkg_never['7ed1f941859987b4'] = nil")
    out = tick(3.0)
    check(not any('WIND default: effects_mission resident' in x or 'WIND on' in x for x in out),
          'wind off during the wait keeps the default off for the visit')
    g.hub_value = 0
    tick(0.0, hub=0, dt=0.0)
    g.hub_value = 1
    lua.execute("pkg_never['7ed1f941859987b4'] = true pkg_ready_calls['7ed1f941859987b4'] = nil")
    out = tick(92)
    check(has(out, 'WIND default: waiting for effects_mission (loading via ds_pkg_ready)'), 'the wait line')
    check(has(out, 'WIND default: FAIL (effects_mission not resident after 90 s'), 'the default gives up after 90 s: ' + repr([x for x in out if 'WIND' in x or 'ENV ship' in x][:6]))
    check(not any('WIND on' in s_ for s_ in out), 'no wind without its package')

    print('companion chunk: %s (%d failures)' % ('FAIL' if failures else 'OK', failures))
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
