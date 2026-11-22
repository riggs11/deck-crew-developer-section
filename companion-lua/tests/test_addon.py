"""Offline test of src/addon.lua in LuaJIT (lupa's luajit21): stub HD2Runtime, World / Unit / Light, EntityManager, the
blend component, ShadingEnvironment, Vector3, ffi and HellForge's Lua bridge. Checks:
- quiet without dev_section.dll; the on line; the baseline record on ship arrival;
- `lights` / `lighton` / `lightrestore` (read-backs, a light that will not take the change is FAIL / CHANGED);
- `ambient` / `exposure` / `sky` from the baseline (never compounding), held / CHANGED 1 s later, `restore`;
- `envset`: packages loaded first (loading -> resident), spawn, priority over the ship's, opacity 0 -> 1 over the fade,
  read back when faded in and at 1 s / 30 s; replacing one; `envclear` destroys it, the ship's environment untouched;
  the midday resource route; weather_settings' time of day; a refused package spawns nothing; unknown names;
- leaving the ship clears the sky, restores the environment and the lights; off the ship commands are ignored.
Run: python test_addon.py (not -I: lupa is a user package)."""
import os
import sys
import tempfile

try:
    import lupa.luajit21 as lupa  # the game's Lua is LuaJIT
except ImportError:
    import lupa

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'src', 'addon.lua')
JOBS_OFF = 'local JOB_HUBDAY, JOB_ARRIVAL_SURVEY, JOB_EXPW = false, false, false'


def legacy_src():
    # 0.1.10 (0.2.153cl1): the arrival survey and hubday are OFF by default; the 0.1.0-0.1.9 checks below run them switched on
    s = open(SRC, encoding='utf-8').read()
    assert s.count(JOBS_OFF) == 1, 'the 0.1.10 job flags line'
    return s.replace(JOBS_OFF, 'local JOB_HUBDAY, JOB_ARRIVAL_SURVEY, JOB_EXPW = true, true, false')


def expw_src():
    # 0.3.0: the exposure watch is off by default; the 0.1.11 checks run it switched on
    return open(SRC, encoding='utf-8').read().replace(JOBS_OFF, 'local JOB_HUBDAY, JOB_ARRIVAL_SURVEY, JOB_EXPW = false, false, true')

STUBS = r'''
logs, timers, laters, state, loaded_dll = {}, {}, {}, 3, false
Vector3 = setmetatable({}, {__call = function(_, x, y, z) return {kind = 'v3', x, y, z} end})
function Vector3.to_elements(v) if type(v) == 'table' and v.kind == 'v3' then return v[1], v[2], v[3] end error('not v3') end
-- the blend component: instance 11 is the ship's, spawned entities get 21, 22, ...
ship_writes = 0
props = {[11] = {exposure = 1.0, exposure_auto_enabled = false, skydome_intensity = 2.0,
                 baked_diffuse_tint = Vector3(0.2, 0.3, 0.32),
                 sun_direction = Vector3(0, -0.5, -0.8660254), sun_color = Vector3(2, 2, 2)}}
has_export, hub_value = true, 1
devcmd_value = 1 -- 0.3.0: the tests send commands (the cfg's dev_commands 1); the release default is checked at the end
proc_lookups, pkg_export, pkg_ready_calls, pkg_fail, pkg_never, pkg_code = {}, false, {}, {}, {}, {}
function hub_fn_impl() return hub_value end
prio, opac = {[11] = 5}, {[11] = 1}
ent_inst, destroyed, spawned, next_inst = {}, {}, {}, 21
local comp = {}
function comp:instances(e)
  if e == 'env_a' then return {11} end
  if ent_inst[e] and not destroyed[e] then return {ent_inst[e]} end
  return {}
end
function comp:get_property(i, k) if type(k) ~= 'string' then return nil end return props[i] and props[i][k] end
function comp:set_property(i, k, v) if i == 11 then ship_writes = ship_writes + 1 end props[i][k] = v end
function comp:priority(i) return prio[i] end
function comp:opacity(i) return opac[i] end
function comp:set_priority(i, p) if i == 11 then ship_writes = ship_writes + 1 end prio[i] = p end
function comp:set_opacity(i, o) if i == 11 then ship_writes = ship_writes + 1 end opac[i] = o end
spawnable = {['content/art_shared/shading_environments/gloom'] = true,
             ['content/art_shared/shading_environments/fire_storm'] = true,
             ['content/art_shared/shading_environments/illuminate_rift_other_planet'] = true,
             ['content/env_shared/assets/weather_settings'] = true}
EntityManager = {shading_environment_blend_component = function(w) return comp end,
  spawn = function(w, path, pos)
    if not spawnable[path] then error('no such entity') end
    local e = 'ent:' .. path .. ':' .. next_inst
    ent_inst[e] = next_inst; props[next_inst] = {exposure = 3.0}; prio[next_inst] = 0; opac[next_inst] = 1
    next_inst = next_inst + 1; spawned[#spawned + 1] = path
    return e end,
  destroy = function(e) destroyed[e] = true end,
  debug_name = function(e) return e end}
Application = {main_world = function() return 'world' end}
se_made, se_destroyed, se_applied = {}, 0, 0
ShadingEnvironment = {apply = function(se) se_applied = se_applied + 1 end, scalar = function(se, k) return 1.5 end}
-- units: a lamp 5 m away with 2 lights, a far lamp 40 m away, a crate with none, a stubborn lamp 3 m away
local function mklight() return {intensity = 0, color = Vector3(1, 1, 1), falloff_start = 0, falloff_end = 3,
    casts_shadows = true, baked = true, type = 'omni', enabled = false, stubborn = false} end
lamp = {name = 'lamp', pos = Vector3(5, 0, 0), lights = {mklight(), mklight()}}
far = {name = 'far', pos = Vector3(40, 0, 0), lights = {mklight()}}
crate = {name = 'crate', pos = Vector3(1, 0, 0), lights = {}}
stub_lamp = {name = 'stubborn', pos = Vector3(0, 3, 0), lights = {mklight()}}
stub_lamp.lights[1].stubborn = true
World = {units = function(w) return {lamp, far, crate, stub_lamp} end,
  entities = function(w)
    local t = {'env_a', 'x'}
    for e in pairs(ent_inst) do if not destroyed[e] then t[#t + 1] = e end end
    return t end,
  create_shading_environment = function(w, name) local se = {name = name} se_made[#se_made + 1] = name return se end,
  destroy_shading_environment = function(w, se) se_destroyed = se_destroyed + 1 end}
Unit = {num_lights = function(u) return #u.lights end, light = function(u, i) return u.lights[i] end,
        world_position = function(u, n) return u.pos end, debug_name = function(u) return u.name end}
Light = {}
for _, g in ipairs({'type', 'intensity', 'color', 'falloff_start', 'falloff_end', 'casts_shadows', 'baked'}) do
  Light[g] = function(l) return l[g] end
end
local function setter(field) return function(l, v)
  if not l.stubborn and not (l.nocolor and field == 'color') then l[field] = v end end end
Light.set_intensity = setter('intensity'); Light.set_color = setter('color'); Light.set_falloff_end = setter('falloff_end')
Light.set_casts_shadows = setter('casts_shadows'); Light.set_baked = setter('baked'); Light.set_enabled = setter('enabled')
package.loaded['mods/skyeshade/hd2runtime'] = {
  mod = function() return {log = function(_, s) logs[#logs + 1] = s end} end,
  every = function(dt, fn) timers[#timers + 1] = fn end,
  after = function(dt, fn) laters[#laters + 1] = fn end,
  game_state = function() return {state = state} end,
  local_player = function() return {position = function() return {x = 0, y = 0, z = 0} end} end,
}
-- HellForge's bridge: each package answers loading once, then resident; ffff... is refused
pkg_calls, hf_lines = {}, {}
local bridge = {
  hellforge_lua_info = function(info) return 1 end,
  hellforge_lua_mod = function(name) return 'hfmod' end,
  hellforge_lua_log = function(m, t) hf_lines[#hf_lines + 1] = t end,
  hellforge_lua_load_package = function(m, id)
    if id == 'ffffffffffffffff' then return 0 end
    pkg_calls[id] = (pkg_calls[id] or 0) + 1
    return pkg_calls[id] == 1 and 1 or 2 end,
  hellforge_lua_last = function(m) return 'no such package' end,
}
local U64 = {}
U64.__index = U64
U64.__mul = function(a, b) return a end
U64.__add = function(a, b) return string.format('%08x%08x', a.hi, b) end
package.loaded['ffi'] = {
  cdef = function() end,
  load = function(name) return bridge end,
  new = function(t, v) if t == 'uint64_t' then return setmetatable({hi = v}, U64) end return {} end,
  cast = function(t, v) return v end,
  sizeof = function() return 40 end,
  string = function(s) return s end,
  C = setmetatable({}, {__index = function(_, name)
    if name == 'GetModuleHandleA' then return function(n)
      if loaded_dll and (n == 'dev_section.dll' or n == 'hellforge_modloader.dll') then return 1 end return nil end end
    if name == 'GetProcAddress' then return function(h, n)
      proc_lookups[n] = (proc_lookups[n] or 0) + 1
      if has_export and n == 'ds_hub_active' then return function() return hub_fn_impl() end end
      if n == 'ds_dev_commands' and devcmd_value ~= nil then return function() return devcmd_value end end
      if pkg_export and n == 'ds_pkg_ready' then return function(id)
        pkg_ready_calls[id] = (pkg_ready_calls[id] or 0) + 1
        if pkg_code[id] then return pkg_code[id] end
        if pkg_fail[id] then return -1 end
        if pkg_never[id] then return 0 end
        return pkg_ready_calls[id] >= 2 and 1 or 0 end end
      return nil end end
    error('no ' .. name) end}),
}
function tick(n) for _ = 1, n or 1 do for _, f in ipairs(timers) do f() end end end
function run_laters() local l = laters laters = {} for _, f in ipairs(l) do f() end end
'''

failures = 0


def check(cond, what):
    global failures
    if not cond:
        failures += 1
        print('FAIL:', what)


def logs(lua):
    t = lua.globals().logs
    return [t[i] for i in range(1, len(t) + 1)]


def main():
    print('runtime:', lupa.LuaRuntime().lua_implementation)
    tmp = tempfile.mkdtemp(prefix='dslua-')
    os.environ['TEMP'] = tmp
    lua = lupa.LuaRuntime(unpack_returned_tuples=True)
    lua.execute(STUBS)
    lua.execute(legacy_src())
    g = lua.globals()
    cmd_file = os.path.join(tmp, 'dev-section-lua-cmd.txt')

    mark = [0]

    def send(text, ticks=1):
        mark[0] = len(logs(lua))
        with open(cmd_file, 'w') as f:
            f.write(text)
        g.tick(ticks)
        return new()

    def new():
        return logs(lua)[mark[0]:]

    def laters():
        mark[0] = len(logs(lua))
        g.run_laters()
        return new()

    def has(lines, *parts):
        return any(all(p in s for p in parts) for s in lines)

    g.tick(4)
    check(logs(lua) == [], 'quiet without dev_section.dll: ' + repr(logs(lua)))

    g.loaded_dll = True
    g.tick(1)
    L = logs(lua)
    check(has(L, 'DSLUA on:', 'HellForge bridge on', 'env _G', 'Application found', 's3d absent'), 'on line: ' + repr(L[:1]))
    check(has(L, 'ENV ship arrival: instance 1', 'exposure=1.000', 'key form string'), 'env record: ' + repr(L))
    check(has(L, 'shading-environment instances (the baseline: 1 of 1 answer an ENV key)'), 'baseline line: ' + repr(L))
    check(len(g.hf_lines) == len(L), 'every line also in the HellForge log')
    check(has(L, 'gate: ds_hub_active() from dev_section.dll'), 'hub gate line')
    check(has(L, 'sun_direction=(0.000 -0.500 -0.866)'), 'the sun in the record')

    # ---- lights (unchanged from 0.1.0) ----
    L = send('lights\n')
    listed = [s for s in L if s.startswith('DSLUA LIGHTS unit')]
    check(len(listed) == 3, 'lamp x2 + stubborn listed, far and crate not: ' + repr(listed))
    check(has(L, 'LIGHTS within 15 m: 3 lights listed (4 units in the world, 3 with lights)'), 'summary')
    check(open(cmd_file).read() == '', 'command file emptied')
    L = send('lighton 30 10')
    on = [s for s in L if s.startswith('DSLUA LIGHTON ') and '(unit' in s]
    check(len(on) == 3 and sum('-> OK' in s for s in on) == 2 and sum('-> FAIL' in s for s in on) == 1,
          'two OK, the stubborn FAIL: ' + repr(on))
    l1 = g.lamp.lights[1]
    check(l1.intensity == 30 and l1.falloff_end == 10 and l1.baked is False and l1.casts_shadows is False
          and l1.enabled is True, 'lamp light 1 set')
    later = [s for s in laters() if '1 s later' in s]
    check(len(later) == 3 and sum('held' in s for s in later) == 2 and sum('CHANGED' in s for s in later) == 1,
          'held: ' + repr(later))
    L = send('lighton 50 8\nlightrestore\n')
    check(has(L, 'LIGHTRESTORE (asked)', '3 of 3 lights read back as before -> OK'), 'light restore: ' + repr(L))
    check(g.lamp.lights[1].intensity == 0 and g.lamp.lights[1].baked is True, 'lamp back to its original')
    check(g.ship_writes == 0, 'lights write nothing to the environment')
    g.lamp.lights[2].nocolor = True
    L = send('lighton')
    check(has(L, '1 OK, 2 FAIL of 3 lights'), 'a light that keeps its colour is FAIL: ' + repr(L))
    later = [s for s in laters() if '1 s later' in s][-3:]
    check(sum('CHANGED' in s for s in later) == 2 and has(later, 'color (1.000 0.780 0.520) -> held'),
          'colour in held: ' + repr(later))
    send('lightrestore')
    g.lamp.lights[2].nocolor = False

    # ---- the sun ----
    L = send('sun')
    check(has(L, 'SUN instance 1: sun_direction=(0.000 -0.500 -0.866) (sun at elevation 60.0, azimuth 0.0), '
              'sun_color=(2.000 2.000 2.000)'), 'sun read: ' + repr(L))
    L = send('sun 6 270 1 0.55 0.28')
    check(has(L, 'SUN elevation 6, azimuth 270, colour (1 0.55 0.28): sun_direction', 'asked (0.995 0.000 -0.105)', '-> OK'),
          'sun direction: ' + repr(L))
    check(has(L, 'sun_color', 'asked (2.000 1.100 0.560)', '-> OK'), 'sun colour keeps the brightness')
    L = send('sun 20 90 1 1 1 0.5')
    check(has(L, 'sun_color', 'asked (1.000 1.000 1.000)'), 'sun intensity x')
    L = send('sun 20')
    check(has(L, 'sun: give <elevation> <azimuth>'), 'sun without an azimuth')
    laters()
    L = send('restore')
    check(has(L, 'restore (asked): 2 of 2 values back') and g.props[11].sun_color[1] == 2, 'sun restored: ' + repr(L))

    # ---- environment steps from the baseline ----
    L = send('ambient 2')
    check(has(L, 'AMBIENT x2: baked_diffuse_tint', 'asked (0.400 0.600 0.640)', '-> OK'), 'ambient: ' + repr(L))
    L = send('exposure 1')
    check(has(L, 'EXPOSURE 1 ev: exposure', 'asked 2.000', 'reads 2.000 -> OK'), 'exposure: ' + repr(L))
    L = send('exposure 1')
    check(has(L, 'before 2.000, baseline 1.000, asked 2.000'), 'exposure does not compound: ' + repr(L))
    L = send('sky 0.5')
    check(has(L, 'SKY x0.5: skydome_intensity', 'asked 1.000', '-> OK'), 'sky: ' + repr(L))
    g.props[11].skydome_intensity = 9.0  # the game puts its own value back
    later = laters()
    check(has(later, 'SKY x0.5: skydome_intensity 1 s later reads 9.000 -> CHANGED'), 'sky CHANGED: ' + repr(later))
    check(has(later, 'EXPOSURE 1 ev: exposure 1 s later reads 2.000 -> held'), 'exposure held')
    L = send('restore')
    check(has(L, 'restore (asked): 3 of 3 values back to the baseline (read back) -> OK'), 'restore: ' + repr(L))
    check(g.props[11].exposure == 1.0 and g.props[11].skydome_intensity == 2.0, 'baseline values back')
    L = send('restore')
    check(has(L, 'restore: nothing was changed'), 'restore twice')
    L = send('exposure')
    check(has(L, 'exposure: give a number'), 'exposure without a number')

    # ---- envset gloom: packages first, then spawn and fade ----
    writes0 = g.ship_writes
    L = send('envset gloom')
    check(has(L, 'ENVSET gloom: entity content/art_shared/shading_environments/gloom, 3 package(s) to load first'),
          'envset line: ' + repr(L))
    check(sum('loading' in s and 'package' in s for s in L) == 3, 'three packages loading')
    check(len(g.spawned) == 0, 'nothing spawned before the packages are resident')
    L = send('')
    check(sum('resident via HellForge load_package' in s for s in L) == 3, 'three resident (fallback route): ' + repr(L))
    check(has(L, 'ENV envset before'), 'probe before the spawn')
    check(has(L, 'ENVSET gloom: spawned entity', 'priority 0.000 -> 15.000', 'opacity 1.000 -> 0', 'exposure=3.000'),
          'spawn line: ' + repr(L))
    check(g.opac[21] == 0 and g.prio[21] == 15, 'our instance at priority 15, opacity 0')
    L = laters()
    check(g.opac[21] == 1, 'faded to 1')
    check(has(L, 'ENVSET gloom faded in: instance 1 opacity 1.000 (asked 1.000), priority 15.000 (asked 15.000) -> OK'),
          'faded in: ' + repr(L))
    check(has(L, 'ENV envset after', 'ours'), 'probe after, ours marked')
    g.opac[21] = 0.4  # something lowers it again
    L = laters()
    check(has(L, 'ENVSET gloom 1 s later', '-> CHANGED') and has(L, 'ENVSET gloom 30 s later'), 'read backs: ' + repr(L))

    # a second envset replaces the first
    L = send('envset fire_storm', ticks=2)
    check(has(L, 'ENVCLEAR gloom (replaced): EntityManager.destroy -> called; its instances now 0 -> OK'),
          'replaced: ' + repr(L))
    check(has(L, "the ship's environment", '-> OK', 'packages stay held'), 'ship untouched after the clear')
    check(g.spawned[2] == 'content/art_shared/shading_environments/fire_storm', 'fire_storm spawned')
    laters()
    L = send('envclear')
    check(has(L, 'ENVCLEAR fire_storm (asked)', '-> OK'), 'envclear: ' + repr(L))
    L = send('envclear')
    check(has(L, 'ENVCLEAR: nothing is set'), 'envclear twice')

    # partial opacity
    L = send('envset gloom 0.3', ticks=2)
    check(has(L, '3 package(s) to load first, opacity 0.300'), 'opacity line: ' + repr(L))
    L = laters()
    check(has(L, 'faded in: instance 1 opacity 0.300 (asked 0.300)', '-> OK'), 'faded to 0.3: ' + repr(L))
    laters()
    send('envclear')
    L = send('envset fire_storm 1.5')
    check(has(L, 'the opacity must be a number in (0, 1]'), 'bad opacity')
    L = send('envset content/art_shared/shading_environments/fire_storm 6d74cfb3e6cf4ce4 0.5', ticks=2)
    check(has(L, 'entity content/art_shared/shading_environments/fire_storm, 1 package(s)', 'opacity 0.500'),
          'path + package + opacity: ' + repr(L))
    laters(); laters()
    send('envclear')

    # the resource route
    L = send('envset midday')
    check(has(L, 'resource core/stingray_renderer/environments/midday/midday, 0 package(s)'), 'midday line: ' + repr(L))
    check(g.se_made[1] == 'core/stingray_renderer/environments/midday/midday', 'create_shading_environment called')
    check(has(L, 'ShadingEnvironment.apply OK') and has(L, 'resource route, our environment exposure=1.500'),
          'midday applied: ' + repr(L))
    applied = g.se_applied
    g.tick(2)
    check(g.se_applied == applied + 2, 'applied again each tick')
    L = send('envclear')
    check(has(L, 'World.destroy_shading_environment -> OK', 'apply called 4 times while it was on, stopped now')
          and g.se_destroyed == 1, 'midday cleared: ' + repr(L))
    applied = g.se_applied
    g.tick(2)
    L = laters()
    check(g.se_applied == applied and has(L, 'ENVCLEAR midday 1 s later: 0 apply calls since the destroy -> gone',
          "the ship's exposure 1.000 (1 of 1 read)"), 'midday read back after the destroy: ' + repr(L))

    # weather_settings with a time of day
    L = send('envset weather_settings 2 0.8', ticks=2)
    check(has(L, '1 package(s) to load first, opacity 0.800, time of day 2'), 'weather line: ' + repr(L))
    check(has(L, 'time_of_day instance 1 before nil, asked 2.000, reads 2.000 -> OK'), 'time of day: ' + repr(L))
    laters()
    send('envclear')

    # a refused package spawns nothing; unknown names
    n_spawned = len(g.spawned)
    L = send('envset content/x/y ffffffffffffffff')
    check(has(L, 'package ffffffffffffffff REFUSED via', '(no such package)') and has(L, 'FAIL (package ffffffffffffffff failed or was refused'),
          'refused: ' + repr(L))
    check(len(g.spawned) == n_spawned, 'nothing spawned after a refusal')
    L = send('envset foo')
    check(has(L, 'envset: unknown "foo"'), 'unknown sky')
    L = send('envset content/nope/missing')
    check(has(L, 'EntityManager.spawn(content/nope/missing) FAIL'), 'spawn failure: ' + repr(L))
    check(g.ship_writes == writes0, 'envset never writes the ship\'s instance')

    # the hub going down (ds_hub_active 1 -> 0) restores everything; back up = a fresh arrival
    send('envset gloom', ticks=2)
    laters()
    send('sky 3')
    g.hub_value = 0
    L = send('')
    check(has(L, 'ENVCLEAR gloom (hub down: ds_hub_active 0)', '-> OK') and
          has(L, 'restore (hub down: ds_hub_active 0): 1 of 1 values back'), 'hub down restores: ' + repr(L))
    L = send('sky 2')
    check(has(L, 'ignored: not on the ship (the hub is not up)'), 'hub down: commands ignored')
    g.hub_value = 1
    L = send('')
    check(has(L, 'ENV ship arrival'), 'hub back up')
    # dev_section.dll gone
    send('sky 3')
    g.loaded_dll = False
    L = send('')
    check(has(L, 'restore (dev_section.dll gone): 1 of 1 values back') and g.props[11].skydome_intensity == 2.0,
          'DLL gone restores: ' + repr(L))
    g.loaded_dll = True
    # an older DLL without the export: the ship state decides
    g.has_export = False
    L = send('', ticks=2)
    check(has(L, 'no ds_hub_active export; the ship state decides') and has(L, 'ENV ship arrival'), 'no export: ' + repr(L))

    # leaving the ship clears and restores everything
    send('envset illuminate_rift_other_planet', ticks=2)
    laters()
    send('sky 3\nlighton')
    g.state = 4
    mark[0] = len(logs(lua))
    g.tick(1)
    L = new()
    check(has(L, 'ENVCLEAR illuminate_rift_other_planet (left the ship)', '-> OK'), 'sky cleared on leaving: ' + repr(L))
    check(has(L, 'restore (left the ship): 1 of 1 values back to the baseline (read back) -> OK'), 'env restored')
    check(has(L, 'LIGHTRESTORE (left the ship)', '-> OK'), 'lights restored')
    check(g.props[11].skydome_intensity == 2.0 and g.lamp.lights[1].intensity == 0, 'values back after leaving')
    L = send('envset gloom')
    check(has(L, 'ignored: not on the ship'), 'off the ship ignored')
    g.state = 3
    L = send('bogus')
    check(has(L, 'unknown command "bogus"'), 'unknown command')

    # two visits (Tester B1): the second arrival records a fresh baseline, and the restore goes back to it
    g.state = 4
    g.tick(1)
    g.props[11].exposure = 1.5  # the game's own value on the next visit
    g.state = 3
    mark[0] = len(logs(lua))
    g.tick(1)
    L = new()
    check(has(L, 'ENV ship arrival: instance 1', 'exposure=1.500') and has(L, '(the baseline:'), 'fresh baseline: ' + repr(L))
    L = send('exposure 1')
    check(has(L, 'baseline 1.500, asked 3.000', '-> OK'), 'steps from the new baseline: ' + repr(L))
    g.state = 4
    mark[0] = len(logs(lua))
    g.tick(1)
    check(has(new(), 'restore (left the ship): 1 of 1 values back') and g.props[11].exposure == 1.5,
          'restored to the second visit baseline, not the first')

    # ---- 0.1.3: game packages through dev_section.dll's ds_pkg_ready ----
    g.state = 3
    g.has_export = True
    g.tick(1)
    g.pkg_export = True
    L = send('envset fire_storm', ticks=1)
    check(has(L, 'package 6d74cfb3e6cf4ce4 loading via ds_pkg_ready'), 'ds_pkg_ready loading: ' + repr(L))
    check(not any('HellForge load_package' in s for s in L), 'no fallback while the export exists')
    L = send('', ticks=1)
    check(has(L, 'package 6d74cfb3e6cf4ce4 resident via ds_pkg_ready') and has(L, 'ENVSET fire_storm: spawned entity'),
          'ds_pkg_ready resident, then spawned: ' + repr(L))
    laters(); laters()
    send('envclear')
    g.pkg_fail['22250fcbc9f02f97'] = True
    n_spawned = len(g.spawned)
    L = send('envset illuminate_rift_other_planet')
    check(has(L, 'package 22250fcbc9f02f97 REFUSED via ds_pkg_ready (ds_pkg_ready answered -1: failed)')
          and has(L, 'FAIL (package 22250fcbc9f02f97 failed'), 'ds_pkg_ready -1 is a plain FAIL: ' + repr(L))
    check(len(g.spawned) == n_spawned, 'nothing spawned on -1')
    # weather_settings' package is not requested at the hub build: w7e answers -1, a later build -2
    g.pkg_code['715dcc69bf13acb0'] = -1
    L = send('envset weather_settings 2')
    check(has(L, 'ds_pkg_ready answered -1: not requested (run the dev command pkgload 715dcc69bf13acb0 first) or it failed'),
          'pkgload hint on -1: ' + repr(L))
    g.pkg_code['715dcc69bf13acb0'] = -2
    L = send('envset weather_settings 2')
    check(has(L, 'ds_pkg_ready answered -2: not requested; run the dev command pkgload 715dcc69bf13acb0 first')
          and has(L, 'FAIL (package 715dcc69bf13acb0'), 'pkgload hint on -2: ' + repr(L))
    g.pkg_code['22250fcbc9f02f97'] = -2
    L = send('envset illuminate_rift_other_planet')
    check(has(L, '-2: not requested; run the dev command pkgload 22250fcbc9f02f97 first'), '-2 on any package')
    check(len(g.spawned) == n_spawned, 'nothing spawned on -1 / -2')
    g.pkg_never['6d74cfb3e6cf4ce4'] = True
    L = send('envset fire_storm', ticks=181)
    check(has(L, 'ENVSET fire_storm: FAIL (packages not resident in 90 s)') and len(g.spawned) == n_spawned,
          'timeout while ds_pkg_ready stays 0: ' + repr(L[-2:]))
    g.pkg_export = False
    # GetProcAddress is resolved every tick (Tester note): a new function behind the export takes effect at once
    before = g.proc_lookups['ds_hub_active']
    g.tick(3)
    check(g.proc_lookups['ds_hub_active'] == before + 3, 'ds_hub_active looked up every tick')
    lua.execute('function hub_fn_impl() return 0 end')
    mark[0] = len(logs(lua))
    g.tick(1)
    check(has(new(), 'hub down: ds_hub_active 0'), 'a replaced export is seen on the next tick: ' + repr(new()) + repr(g.state) + repr(g.hub_value))
    lua.execute('function hub_fn_impl() return hub_value end')
    g.tick(1)

    # ---- 0.1.3: run a93f85c0's environment (no ENV key answers; the component has its own fields) ----
    lua3 = lupa.LuaRuntime(unpack_returned_tuples=True)
    lua3.execute(STUBS)
    lua3.execute("props[11] = {shading_environment = 'content/ship/env'}; prio[11] = 0; opac[11] = 0; loaded_dll = true")
    lua3.execute(legacy_src())
    g3 = lua3.globals()
    g3.tick(1)
    L3 = logs(lua3)
    check(has(L3, 'no property answered') and has(L3, '(the baseline: 0 of 1 answer an ENV key; the steps have nothing to work from)'),
          'nil baseline said plainly: ' + repr(L3))
    check(has(L3, 'ENVPROPS ship arrival: instances(entity env_a) returned 1 value(s)'), 'raw instances logged')
    check(has(L3, 'ENVPROPS ship arrival: instance 1 (number): shading_environment=content/ship/env'), 'component field found')
    check(has(L3, 'ENVPROPS ship arrival: 1 instances surveyed; answered: shading_environment on 1'), 'survey summary: ' + repr(L3[-3:]))
    m3 = len(L3)
    with open(cmd_file, 'w') as f:
        f.write('exposure 1' + chr(10) + 'envset midday' + chr(10))
    g3.tick(1)
    L3 = logs(lua3)[m3:]
    check(has(L3, 'EXPOSURE 1 ev: FAIL (no instance has that value'), 'no OK on a nil baseline: ' + repr(L3))
    check(has(L3, "the ship's exposure: nothing read (nil on all 1 instances; see ENVPROPS)"), 'nil read said plainly')
    check(not any('-> OK' in s for s in L3), 'no OK line from nil reads')
    m3 = len(logs(lua3))
    with open(cmd_file, 'w') as f:
        f.write('envclear' + chr(10))
    g3.tick(1)
    L3 = logs(lua3)[m3:]
    check(has(L3, 'UNKNOWN (nothing was read at the baseline)'), 'envclear compares nothing -> UNKNOWN: ' + repr(L3))
    check(g3.ship_writes == 0, 'nothing written to the nil environment')

    # an environment with no sun keys: a plain FAIL, nothing written
    lua2 = lupa.LuaRuntime(unpack_returned_tuples=True)
    lua2.execute(STUBS)
    lua2.execute('props[11].sun_direction = nil; props[11].sun_color = nil; loaded_dll = true')
    lua2.execute(legacy_src())
    g2 = lua2.globals()
    g2.tick(1)
    with open(cmd_file, 'w') as f:
        f.write('sun' + chr(10) + 'sun 6 270 1 0.55 0.28' + chr(10))
    g2.tick(1)
    L2 = logs(lua2)
    check(has(L2, 'SUN: FAIL (no instance answers a sun direction or colour; tried'), 'sun read FAIL: ' + repr(L2))
    check(has(L2, 'SUN elevation 6, azimuth 270', 'FAIL (no instance answers a sun direction or colour, so the sun '
              'cannot be set from here)'), 'sun set FAIL')
    check(g2.ship_writes == 0, 'nothing written without sun keys')

    # ---- 0.1.6 envdc: the env entities' DataComponent (Backend; code-research 13.4) ----
    lua4 = lupa.LuaRuntime(unpack_returned_tuples=True)
    lua4.execute(STUBS)
    lua4.execute(r'''
dcv = {dc1 = {exposure = 1.25, skydome_intensity = 1.0, baked_diffuse_tint = Vector3(1, 1, 1)}, other = {fog = 0.5}}
dc_spawned_ok = {}
local dc = {}
function dc:instances(e)
  if e == 'env_dc' then return {'dc1', 'other'} end
  if dc_spawned_ok[e] and not destroyed[e] then return {'copy1'} end
  return {}
end
function dc:get_property(i, k) if type(k) ~= 'string' then return nil end return dcv[i] and dcv[i][k] end
function dc:set_property(i, k, v) dcv[i][k] = v end
EntityManager.data_component = function() return dc end
local old_entities = World.entities
World.entities = function(w) local t = old_entities(w) t[#t + 1] = 'env_dc' return t end
local old_spawn = EntityManager.spawn
EntityManager.spawn = function(w, path, pos)
  if path == '#ID[015e4293476ba62b]' then dcv.copy1 = {exposure = 1.25} dc_spawned_ok['copy:' .. path] = true
    ent_inst['copy:' .. path] = 90 prio[90] = 0 opac[90] = 0 props[90] = {} return 'copy:' .. path end
  return old_spawn(w, path, pos) end
loaded_dll = true
''')
    lua4.execute(legacy_src())
    g4 = lua4.globals()
    g4.tick(1)

    def send4(text, ticks=1):
        m = len(logs(lua4))
        with open(cmd_file, 'w') as f:
            f.write(text)
        g4.tick(ticks)
        return logs(lua4)[m:]

    L4 = send4('envdc\n')
    check(has(L4, 'ENVDC asked: entity env_dc', 'exposure=1.250', 'skydome_intensity=1.000'), 'envdc lists the instance: ' + repr(L4))
    check(has(L4, '1 instances answer exposure (key form string) -> OK (read only)'), 'envdc summary: ' + repr(L4))
    check(not has(L4, 'other'), 'an instance without exposure is not listed')
    L4 = send4('envdcset exposure 4\n')
    check(has(L4, 'ENVDCSET exposure on env_dc: 1.250 -> 4.000, set_property answered, read back 4.000 -> OK'), 'envdcset: ' + repr(L4))
    L4 = send4('', 1)
    check(has(L4, 'ENVDCSET exposure on env_dc at the next tick: 4.000 -> held (OK)'), 'the next-tick read: ' + repr(L4))
    L4 = send4('', 2)
    check(has(L4, 'ENVDCSET exposure on env_dc at 1 s: 4.000 -> held (OK)'), 'the 1 s read: ' + repr(L4))
    L4 = send4('envdcset nokey 2\n')
    check(has(L4, 'ENVDCSET nokey: no found instance has this key -> FAIL'), 'a missing key: ' + repr(L4))
    L4 = send4('envdcrestore\n')
    check(has(L4, 'ENVDC restore (asked): 1 of 1 values back', '-> OK') and g4.dcv.dc1.exposure == 1.25, 'envdcrestore: ' + repr(L4))
    # 0.1.6 (the Tester B2 / N6): non-finite and two-number values refused, nothing written
    for bad in ('envdcset exposure nan', 'envdcset exposure inf', 'envdcset sun_color 1 nan 1', 'envdcset exposure 1 2', 'envdcset exposure 0x10'):
        L4 = send4(bad + chr(10))
        check(has(L4, '-> REFUSED') and g4.dcv.dc1.exposure == 1.25, bad + ' refused: ' + repr(L4))
    L4 = send4('envdcspawn\n')
    check(has(L4, 'ENVDCSPAWN #ID[015e4293476ba62b]: entity copy:#ID[015e4293476ba62b], blend instance 1: priority 1000.000, opacity 1.000'), 'envdcspawn: ' + repr(L4))
    check(has(L4, '1 DataComponent instance(s) -> OK'), 'envdcspawn summary: ' + repr(L4))
    L4 = send4('envdcset exposure 2\n')
    check(has(L4, 'ENVDCSET exposure on our copy 015e4293476ba62b: 1.250 -> 2.000'), 'envdcset writes our copy too: ' + repr(L4))
    L4 = send4('envdcspawn' + chr(10))
    check(has(L4, 'already spawned', '-> REFUSED'), 'a second copy of the same id refused (N7): ' + repr(L4))
    lua4.execute('hub_value = 0')
    L4 = send4('', 1)
    check(has(L4, 'ENVDC restore (hub down: ds_hub_active 0): 2 of 2 values back (read back), 1 of 1 copies destroyed (no instance left) -> OK'), 'hub down restores: ' + repr(L4))
    check(g4.dcv.dc1.exposure == 1.25, 'the live value back after hub down')

    # 0.1.6 (B1): data_component() gone at hub down: a FAIL line, the values kept
    lua4.execute('hub_value = 1')
    send4('', 1)
    send4('envdcset exposure 3' + chr(10))
    lua4.execute('EntityManager.data_component = function() error("gone") end; hub_value = 0')
    L4 = send4('', 1)
    check(has(L4, 'EntityManager.data_component() unavailable: 1 changed values NOT put back', '-> FAIL'), 'no DataComponent at hub down: ' + repr(L4))
    # 0.1.6 (B2): wind's numbers
    lua4.execute('hub_value = 1')
    send4('', 1)
    for bad in ('wind 1 0 nan', 'wind 1 0 inf', 'wind nan 0 4', 'wind 1 0 4 nan', 'wind 1 0 -4', 'wind 0 0 5'):
        L4 = send4(bad + chr(10))
        check(has(L4, 'wind: give dx dy speed', '-> REFUSED'), bad + ' refused: ' + repr(L4))

    # ---- 0.1.7 hubday: the ship's active env entities get the day values by key (Backend; code-research/hub-daylight.md 5-6) ----
    lua5 = lupa.LuaRuntime(unpack_returned_tuples=True)
    lua5.execute(STUBS)
    lua5.execute(r"""
hd = {a = {['#ID[214b0356]'] = false, ['#ID[42951e83]'] = Vector3(0, 0, 0), ['#ID[6d8e4cc2]'] = 1.0},
      f = {['#ID[87f2401c]'] = 0, ['#ID[7225db59]'] = 1.0}}
hd_writes = 0
local dc = {}
function dc:instances(e)
  if e == 'ship_atmo' then return {'a'} end
  if e == 'fogent' then return {'f'} end
  return {}
end
function dc:get_property(i, k) if type(k) ~= 'string' then return nil end return hd[i] and hd[i][k] end
function dc:set_property(i, k, v) if hd[i] and hd[i][k] ~= nil then hd[i][k] = v hd_writes = hd_writes + 1 end end
EntityManager.data_component = function() return dc end
EntityManager.debug_name = function(e) if e == 'ship_atmo' then return '#ID[015e4293476ba62b]' end return e end
local old_entities = World.entities
World.entities = function(w) local t = old_entities(w) t[#t + 1] = 'ship_atmo' t[#t + 1] = 'fogent' return t end
loaded_dll = true
""")
    src5 = legacy_src()
    # a 5-row table for the test (the real one is generated)
    a5, b5 = src5.find('-- HUBDAY BEGIN'), src5.find('-- HUBDAY END')
    src5 = src5[:a5] + """local HUBDAY = {
    {e = '015e4293476ba62b', c = 'atmosphere', k = '214b0356', t = 'b', s = 0, v = 1},
    {e = '015e4293476ba62b', c = 'atmosphere', k = '42951e83', t = 'v', s = {0, 0, 0}, v = {5.5, 13, 30}},
    {e = '015e4293476ba62b', c = 'atmosphere', k = '6d8e4cc2', t = 'f', s = 1, v = 3},
    {e = '6bcb56a58f70b487', c = 'volumetric_clouds', k = '87f2401c', t = 'b', s = 0, v = 1},
    {e = '6bcb56a58f70b487', c = 'fog', k = '7225db59', t = 'f', s = 1, v = 0.5},
}
""" + src5[b5 + len('-- HUBDAY END'):]
    lua5.execute(src5)
    g5 = lua5.globals()

    def send5(text, ticks=1):
        m = len(logs(lua5))
        with open(cmd_file, 'w') as f:
            f.write(text)
        g5.tick(ticks)
        return logs(lua5)[m:]

    L5 = send5('', 6)  # on, the ship arrival, 2 s
    check(has(L5, 'HUBDAY (the hub is up): ship entity 015e4293476ba62b -> by name #id[015e4293476ba62b]'), 'hubday finds the atmosphere entity by name: ' + repr(L5))
    check(has(L5, 'ship entity 6bcb56a58f70b487 -> by its keys (2 of 2 answer'), 'hubday finds the fog entity by its keys: ' + repr(L5))
    check(has(L5, 'HUBDAY atmosphere 214b0356 (key form string): false -> true', 'read back true -> OK'), 'a boolean stays a boolean: ' + repr(L5))
    check(has(L5, 'HUBDAY atmosphere 42951e83', '-> (5.500 13.000 30.000)', '-> OK'), 'a vector: ' + repr(L5))
    check(has(L5, 'HUBDAY volumetric_clouds 87f2401c', '0.000 -> 1.000', '-> OK'), 'a number flag stays a number: ' + repr(L5))
    check(has(L5, '5 of 5 day values written and read back on 2 ship entities -> DAY ON'), 'DAY ON: ' + repr(L5))
    check(g5.hd.a['#ID[6d8e4cc2]'] == 3 and g5.hd.f['#ID[7225db59]'] == 0.5, 'the live values are the day ones')
    lua5.execute("hd.a['#ID[6d8e4cc2]'] = 1.0")
    L5 = send5('', 2)
    check(has(L5, 'HUBDAY hold atmosphere 6d8e4cc2: the game changed it to 1.000: written back (1 rewrites)') and g5.hd.a['#ID[6d8e4cc2]'] == 3, 'held: ' + repr(L5))
    L5 = send5('hublight night\n')
    check(has(L5, 'HUBDAY restore (hublight night): 5 of 5 ship values back (read back) -> OK') and g5.hd.a['#ID[6d8e4cc2]'] == 1 and g5.hd.a['#ID[214b0356]'] is False,
          'night restores the originals: ' + repr(L5))
    L5 = send5('', 4)
    check(not has(L5, 'HUBDAY ('), 'night stays: ' + repr(L5))
    L5 = send5('hublight day\n')
    check(has(L5, 'DAY ON'), 'hublight day: ' + repr(L5))
    lua5.execute('hub_value = 0')
    L5 = send5('', 1)
    check(has(L5, 'HUBDAY restore (hub down: ds_hub_active 0): 5 of 5 ship values back (read back) -> OK') and g5.hd.f['#ID[87f2401c]'] == 0, 'hub down restores: ' + repr(L5))
    L5 = send5('', 1)
    lua5.execute('hub_value = 1')
    L5 = send5('', 6)
    check(has(L5, 'DAY ON'), 'the next visit: day again by default: ' + repr(L5))

    # ---- 0.1.8: Main's run 572cdb46 (every debug name ""): the match by resource, the scan log, the retry, the best effort ----
    def run6(setup, ticks):
        l6 = lupa.LuaRuntime(unpack_returned_tuples=True)
        l6.execute(STUBS)
        l6.execute(setup)
        l6.execute(src5)
        g6 = l6.globals()
        g6.tick(ticks)
        return l6, logs(l6)
    base6 = r"""
hd = {a = {['#ID[214b0356]'] = false, ['#ID[42951e83]'] = Vector3(0, 0, 0), ['#ID[6d8e4cc2]'] = 1.0, exposure = 1.0},
      f = {['#ID[87f2401c]'] = 0, ['#ID[7225db59]'] = 1.0}}
local dc = {}
function dc:instances(e)
  if e == 'e17' then return {'a'} end
  if e == 'e24' then return {'f'} end
  return {}
end
function dc:get_property(i, k) if type(k) ~= 'string' then return nil end return hd[i] and hd[i][k] end
function dc:set_property(i, k, v) if hd[i] and hd[i][k] ~= nil then hd[i][k] = v end end
EntityManager.data_component = function() return dc end
EntityManager.debug_name = function(e) return '' end
local old_entities = World.entities
World.entities = function(w) local t = old_entities(w) t[#t + 1] = 'e17' t[#t + 1] = 'e24' return t end
loaded_dll = true
"""
    l6, L6 = run6(base6 + "EntityManager.resource_id = function(e) if e == 'e17' then return '#ID[015e4293476ba62b]' end if e == 'e24' then return '6bcb56a58f70b487' end return nil end\n", 6)
    check(has(L6, 'ship entity 015e4293476ba62b -> by resource #id[015e4293476ba62b] (EntityManager.resource_id)'), 'by resource: ' + repr(L6))
    check(has(L6, '5 of 5 day values written and read back on 2 ship entities -> DAY ON'), 'by resource: DAY ON: ' + repr(L6))
    # no reader, the keys hidden from the fingerprint: the scan log, the retries, the best effort at 30 s
    hide = "hd.f = {} hd.a = {exposure = 1.0, ['#ID[214b0356]'] = false}\n"
    l6, L6 = run6(base6 + hide, 6)
    check(has(L6, 'HUBDAY scan: entity e17, resource ? (no reader answered): dc 1: 1 of 5 day keys answer (form string), exposure=1.000'), 'the scan line: ' + repr(L6))
    check(has(L6, 'HUBDAY scan: ', 'with DataComponent instances', 'the resource reader: none answered (tried resource_id'), 'the scan summary: ' + repr(L6))
    check(has(L6, 'no ship env entity found yet: again in 2 s (up to 30 s)'), 'the retry: ' + repr(L6))
    l6.globals().tick(70)
    L6 = logs(l6)
    check(has(L6, 'BEST EFFORT: the first instance answering exposure (e17)'), 'the best effort at 30 s: ' + repr(L6[-12:]))
    # 0.1.9 (the Tester B1): best effort maps both entities to one instance; a key in both (81836beb) written twice; the restore must
    # put back the FIRST original (0), not the first row's day value
    l7 = lupa.LuaRuntime(unpack_returned_tuples=True)
    l7.execute(STUBS)
    NL = chr(10)
    l7.execute(base6 + "hd.f = {} hd.a = {exposure = 1.0, ['#ID[81836beb]'] = 0}" + NL)
    src7 = src5.replace("local HUBDAY = {", "local HUBDAY = {" + NL + "    {e = '015e4293476ba62b', c = 'atmosphere', k = '81836beb', t = 'b', s = 0, v = 1}," + NL
                        + "    {e = '6bcb56a58f70b487', c = 'fog', k = '81836beb', t = 'b', s = 0, v = 1},", 1)
    l7.execute(src7)
    g7 = l7.globals()
    g7.tick(76)
    check(g7.hd.a['#ID[81836beb]'] == 1, 'best effort wrote the shared key: ' + repr(logs(l7)[-6:]))
    m7 = len(logs(l7))
    with open(cmd_file, 'w') as f:
        f.write('hublight night' + NL)
    g7.tick(1)
    L7 = logs(l7)[m7:]
    check(g7.hd.a['#ID[81836beb]'] == 0 and has(L7, 'HUBDAY restore (hublight night):', '-> OK'), 'B1: the first original back, the OK true: ' + repr(L7))
    # ---- 0.1.10 (0.2.153cl1; Riggs: "everything dims out ... things run behind the screen"): the real defaults ----
    l8 = lupa.LuaRuntime(unpack_returned_tuples=True)
    l8.execute(STUBS)
    l8.execute('loaded_dll = true')
    l8.execute(open(SRC, encoding='utf-8').read())
    g8 = l8.globals()
    w8 = g8.ship_writes
    g8.tick(80)  # 40 s on the hub: past hubday's 2 s wait and its 30 s of tries
    L8 = logs(l8)
    check(not has(L8, 'ENV ship arrival') and not has(L8, 'ENVPROPS ship arrival'), 'cl1: no ENV / prop survey at arrival: ' + repr(L8[:6]))
    check(not has(L8, 'HUBDAY'), 'cl1: no hubday scan / write / hold without `hublight day`: ' + repr([x for x in L8 if 'HUBDAY' in x][:3]))
    check(g8.ship_writes == w8, 'cl1: nothing written to the ship environment in 40 s (%d writes)' % (g8.ship_writes - w8))
    check(has(L8, 'JOBS (companion 0.3.0): wind: ON', 'hubday: off', 'arrival ENV / prop survey: off', 'envdc / envdcset / DC_KEYS: idle'), 'cl1: the JOBS line at arrival: ' + repr([x for x in L8 if 'JOBS' in x]))
    check(sum('JOBS (companion' in x for x in L8) == 1, 'cl1: one JOBS line a visit')
    m8 = len(L8)
    with open(cmd_file, 'w') as f:
        f.write('jobs' + chr(10))
    g8.tick(1)
    check(has(logs(l8)[m8:], 'JOBS (companion 0.3.0)', 'hubday: off'), 'cl1: `jobs` prints the line')
    m8 = len(logs(l8))
    with open(cmd_file, 'w') as f:
        f.write('hublight day' + chr(10))
    g8.tick(1)
    check(has(logs(l8)[m8:], 'HUBDAY'), 'cl1: `hublight day` turns hubday on: ' + repr(logs(l8)[m8:][:3]))
    # ---- 0.1.11 (cl1a): the exposure watch + the auto-exposure check, read only, 180 s then stops ----
    l9 = lupa.LuaRuntime(unpack_returned_tuples=True)
    l9.execute(STUBS)
    l9.execute(base6 + "hd.w = {['#ID[55615813]'] = true, ['#ID[efc82d51]'] = 0.225, ['#ID[a802f64c]'] = 4.5}\n"
               "local oi = dc.instances function dc:instances(e) if e == 'wx' then return {'w'} end return oi(self, e) end\n"
               "local oe = World.entities World.entities = function(w) local t = oe(w) t[#t + 1] = 'wx' return t end\n"
               "dc_sets = 0 local os_ = dc.set_property function dc:set_property(i, k, v) dc_sets = dc_sets + 1 return os_(self, i, k, v) end\n")
    l9.execute(expw_src())
    g9 = l9.globals()
    g9.tick(400)  # 200 s on the hub
    L9 = logs(l9)
    check(has(L9, 'AUTOEXP SUSPECT: entity wx', 'exposure_auto_enabled = true', 'exposure_target 0.225', 'no write'), 'cl1a: the auto-exposure suspect logged: ' + repr([x for x in L9 if 'AUTOEXP' in x]))
    check(has(L9, 'AUTOEXP: ', '1 carry it'), 'cl1a: the scan summary')
    ex = [x for x in L9 if 'EXPOSURE ' in x and '(read only, 0xA802F64C)' in x]
    check(len(ex) == 19 and 'wx/1 (res ?) 4.500' in ex[0] and 'e17/1' in ex[0], 'cl1a: 19 exposure reads (2 s, then every 10 s to 182 s): %d %r' % (len(ex), ex[:2]))
    check(has(L9, 'EXPOSURE watch done: 19 samples over 180 s; stopped'), 'cl1a: the watch stops by itself')
    check(g9.dc_sets == 0 and g9.ship_writes == 0, 'cl1a: nothing written (%s dc sets)' % g9.dc_sets)
    m9 = len(L9)
    g9.tick(100)
    check(not any('EXPOSURE' in x for x in logs(l9)[m9:]), 'cl1a: silent after 180 s')
    with open(cmd_file, 'w') as f:
        f.write('expwatch' + chr(10))
    g9.tick(1)
    check(any('EXPOSURE watch start' in x for x in logs(l9)[m9:]), 'cl1a: `expwatch` starts it again')
    l10 = lupa.LuaRuntime(unpack_returned_tuples=True)
    l10.execute(STUBS)
    l10.execute(base6)
    l10.execute(expw_src())
    l10.globals().tick(6)
    check(has(logs(l10), 'AUTOEXP: ', 'none carries exposure_auto_enabled (0x55615813) -> no auto exposure in the world'), 'cl1a: none found said plainly: ' + repr([x for x in logs(l10) if 'AUTOEXP' in x]))
    # ---- 0.3.0: the release defaults: the command file inert without the dev commands; the exposure watch off ----
    l11 = lupa.LuaRuntime(unpack_returned_tuples=True)
    l11.execute(STUBS)
    l11.execute('loaded_dll = true devcmd_value = 0')
    l11.execute(open(SRC, encoding='utf-8').read())
    g11 = l11.globals()
    g11.tick(4)
    with open(cmd_file, 'w') as f:
        f.write('sky 0.5' + chr(10))
    g11.tick(4)
    L11 = logs(l11)
    check(open(cmd_file).read() == 'sky 0.5' + chr(10) and not any('SKY' in x for x in L11), 'rl1: dev_commands 0: the command file not read, not run, not emptied')
    check(any('the command file: not read (dev commands off)' in x and 'exposure watch + auto-exposure check: off' in x for x in L11), 'rl1: the JOBS line says so: ' + repr([x for x in L11 if 'JOBS' in x]))
    check(not any('AUTOEXP' in x or 'EXPOSURE' in x for x in L11), 'rl1: no exposure watch, no auto-exposure scan')
    l11.execute('devcmd_value = nil')  # an older DLL without the export: off too
    g11.tick(2)
    check(open(cmd_file).read() == 'sky 0.5' + chr(10), 'rl1: no ds_dev_commands export: still not read')
    l11.execute('devcmd_value = 1')
    g11.tick(1)
    check(any('SKY x0.5' in x for x in logs(l11)), 'rl1: dev_commands 1: read and run')
    print('companion addon: %s (%d failures)' % ('FAIL' if failures else 'OK', failures))
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
