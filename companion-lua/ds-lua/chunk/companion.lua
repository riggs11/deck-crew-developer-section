-- made by tools/make_companion.py from src/addon.lua: do not edit
-- Developer Section companion (riggs) 0.3.0 (0.3.0: the public open-source release: the command file read only when dev_section.cfg turns the dev commands on (ds_dev_commands), the exposure watch off; 0.1.11: the read-only exposure watch (10 s for 180 s) and the auto-exposure check, 0.2.153cl1a; 0.1.10: the background jobs OFF by default, hubday and the arrival survey, a JOBS line, 0.2.153cl1; 0.1.9: hubday's restore in reverse, the Tester B1; 0.1.7: the hub daylight, hubday; 0.1.8: its entity search by resource, the scan log, the retry): lighting-mode probes and the hub wind (0.1.6: envdc, the env entities' DataComponent). Sky swaps, environment steps,
-- lights, wind. From 0.1.5 it ships only embedded in dev-section (ds-lua); the separate pack is retired.
-- Our own code (Coder, 2026-11-21). Open source from 0.3.0: this file is the readable source; the build embeds it (ds-lua make_chunk.py
-- strips comments and indentation only).
-- Quiet unless dev_section.dll is loaded. Commands come from a file, no keys: %TEMP%\dev-section-lua-cmd.txt (one per
-- line; the file is emptied once read):
--   envset <name|path> [pkg..] [opacity]  a sky / environment over the ship's: gloom | fire_storm |
--                               illuminate_rift_other_planet | midday | weather_settings [tod] | an entity path (+ its
--                               package hashes). Loads its packages, spawns it at a higher priority and fades it in over
--                               2 s to the opacity (1), read back 1 s / 30 s
--   envclear                    destroys it; the ship's own environment was never written by envset
--   ambient x | exposure ev | sky x   the ship's environment from its baseline (x times, 2^ev times); never compounds
--   sun [elev azim [r g b [x]]] the sun (directional_light_2): read it, or set its direction / colour (x = brightness)
--   restore                     every environment value back to the baseline
--   lights [r] | lighton [intensity] [range] | lightrestore   the lights near the player (the C route's cross-check)
--   probe                       the shading environment record again
-- Gate: dev_section.dll's ds_hub_active() (else the ship state). Everything is put back when it goes 1 -> 0, the DLL is
-- gone or the ship is left (Bingus has no unload callback: no hot reload). GUESS marks: the blend call / key forms (code-research/review-research.md
-- 7.3 / 8.3), the light index base, the intensity scale and the time-of-day key.

-- ds_lua shim (tools/make_companion.py): HD2Runtime's calls on DsLuaTick / DsLuaLog
local ds_hub, ds_pos, ds_every, ds_after = 0, nil, {}, {}
local hd2 = {
    mod = function() return {log = function(_, s) s = tostring(s) if s:sub(1, 6) == 'DSLUA ' then s = s:sub(7) end DsLuaLog(s) end} end,
    every = function(dt, fn) ds_every[#ds_every + 1] = {dt = dt, t = 0, fn = fn} end,
    after = function(dt, fn) ds_after[#ds_after + 1] = {t = dt, fn = fn} end,
    game_state = function() return {state = ds_hub == 1 and 3 or 0} end,
    local_player = function()
        if not ds_pos then return nil end
        local p = ds_pos
        return {position = function() return p end}
    end,
}
-- the embedded companion marks itself, and watches for the old companion pack (Bingus / HD2Runtime addon
-- mods/riggs/dev_section_lua) in the same state: both would pass the gate and fight over the baselines and the command file
rawset(_G, '__ds_lua_embedded', true)
local ds_pack_t = 10
local function ds_pack_running()
    local ok, found = pcall(function()
        local loaded = rawget(_G, 'package') and package.loaded or {}
        for k in pairs(loaded) do
            if type(k) == 'string' and k:find('dev_section_lua', 1, true) then return k end
        end
    end)
    return ok and found or nil
end
DsLuaTick = function(dt, hub, x, y, z)
    ds_hub = hub
    ds_pos = {x = x, y = y, z = z}
    ds_pack_t = ds_pack_t + dt
    if ds_pack_t >= 10 then
        ds_pack_t = 0
        local pack = ds_pack_running()
        if pack then
            DsLuaLog('the old companion pack is also running (' .. pack .. '): remove it (mods/riggs/dev_section_lua and the '
                .. 'Bingus / HD2Runtime entries). This embedded one stays active; the two share the command file and fight over '
                .. 'the baselines')
        end
    end
    if hub == 1 and #ds_after > 0 then
        local due, keep = {}, {}
        for _, a in ipairs(ds_after) do a.t = a.t - dt if a.t <= 0 then due[#due + 1] = a else keep[#keep + 1] = a end end
        ds_after = keep
        for _, a in ipairs(due) do
            local ok, err = pcall(a.fn) -- 0.1.6 (the Tester N4): one error must not skip the others
            if not ok then DsLuaLog('a timer failed: ' .. tostring(err)) end
        end
    elseif hub == 0 then
        ds_after = {} -- read-backs and fades of a hub that is gone
    end
    for _, e in ipairs(ds_every) do
        e.t = e.t + dt
        local run = hub == 0 or e.t >= e.dt
        if hub == 0 then e.t = 0 elseif run then e.t = math.min(e.t - e.dt, e.dt) end
        if run then
            local ok, err = pcall(e.fn) -- 0.1.6 (N4): each timer on its own; the close call reaches every restore
            if not ok then DsLuaLog('a timer failed: ' .. tostring(err)) end
        end
    end
end
local mod = hd2.mod()
local has_ffi, ffi = pcall(require, 'ffi')

local SHIP = 3
local CMD_FILE = 'dev-section-lua-cmd.txt'
local DEFAULT_RADIUS, DEFAULT_INTENSITY, DEFAULT_RANGE = 15, 20, 12
local WARM = {1.0, 0.78, 0.52}
local FADE_TIME, FADE_STEPS, LOAD_TIMEOUT = 2.0, 20, 90

local ENV_KEYS = {'exposure', 'exposure_auto_enabled', 'exposure_target', 'exposure_minimum', 'exposure_maximum',
    'skydome_intensity', 'baked_diffuse_tint', 'baked_diffuse_tint_intensity', 'baked_diffuse_intensity',
    'sun_direction', 'sun_color', 'sun_intensity'}
-- directional_light_2's variables (GUESS names: Stingray's mapping; the probe logs which answer)
local SUN_DIR_KEYS = {'sun_direction', 'directional_light_direction', 'light_direction'}
local SUN_COLOR_KEYS = {'sun_color', 'directional_light_color', 'light_color'}

-- the skies (code-research/review-research.md 8.1 / 8.2; packages from `hd2.py where`, each "as entity")
local SHADING = 'content/art_shared/shading_environments/'
local SKIES = {
    gloom = {path = SHADING .. 'gloom', packages = {'3f1bd2bf6e12ae11', '836681cab5300fb8', 'a6679583d3b0f2cf'}},
    fire_storm = {path = SHADING .. 'fire_storm', packages = {'6d74cfb3e6cf4ce4'}},
    illuminate_rift_other_planet = {path = SHADING .. 'illuminate_rift_other_planet', packages = {'22250fcbc9f02f97'}},
    weather_settings = {path = 'content/env_shared/assets/weather_settings', packages = {'715dcc69bf13acb0'}},
    -- Stingray's own shading_environment resource, in the boot package (resident): the resource route
    midday = {resource = 'core/stingray_renderer/environments/midday/midday', packages = {}},
}
-- packages dev-section does not request at the hub build (Backend w7e): Main loads them with the dev command pkgload
local MANUAL_PKGS = {['715dcc69bf13acb0'] = true}

-- the hub wind (code-research/review-research.md 12.1 / 12.3 route 2): Stingray's global_direction vector-field effect
-- on the world's "wind" field, from packages/content/effects_mission (10.6 MB; Main runs pkgload first)
local WIND_PKG = '7ed1f941859987b4'
local WIND_EFFECT = 'core/entities/vector_fields/global_direction/global_direction'
local WIND_STEP = 0.1  -- the gust curve's update, seconds
-- on by default (Riggs: features ship on, commands only tune or turn off): from the west, speed 4, gusts on, as soon as
-- effects_mission is resident (dev-section requests it at the hub build); `wind off` turns it off for the visit
local WIND_AUTO = {dx = 1, dy = 0, speed = 4, gust = 0.6}
local WIND_AUTO_WAIT = 90

-- the game's globals table errors on an unknown name (Transport Helicopters): look them up raw
local function G(name)
    local v = rawget(_G, name)
    if v == nil then local s = rawget(_G, 's3d') if type(s) == 'table' then v = rawget(s, name) end end
    return v
end

-- ---- ffi: dev-section, the command file, HellForge's Lua bridge -------------------------------------------------
local cdefs_done = false
local function cdefs()
    if cdefs_done or not has_ffi then return has_ffi end
    cdefs_done = true
    pcall(ffi.cdef, [[
        void* GetModuleHandleA(const char* name);
        void* GetProcAddress(void* module, const char* name);
        unsigned long GetTempPathA(unsigned long size, char* buffer);
        void* CreateFileA(const char* name, unsigned long access, unsigned long share, void* sec, unsigned long disp,
                          unsigned long flags, void* tmpl);
        int ReadFile(void* file, void* buffer, unsigned long size, unsigned long* read, void* overlapped);
        int CloseHandle(void* handle);
        typedef struct { uint32_t size, bridge, sdk, ready; const char* build; const char* logs; } DsHfLuaInfo;
        int hellforge_lua_info(DsHfLuaInfo* info);
        void* hellforge_lua_mod(const char* name);
        void hellforge_lua_log(void* mod, const char* text);
        int hellforge_lua_load_package(void* mod, uint64_t package);
        const char* hellforge_lua_last(void* mod);
    ]])
    return true
end

local function module_loaded(name)
    if not cdefs() then return false end
    local ok, h = pcall(function() return ffi.C.GetModuleHandleA(name) end)
    return ok and h ~= nil
end

-- the hub gate: dev_section.dll's ds_hub_active() (Backend w7: 1 while the ship room is up and the hub is built; an
-- interlocked read, any thread). Answers 'gone' (no DLL), 1 / 0, or 'no export' (an older DLL: the ship state decides)
-- an export of dev_section.dll, looked up on every call (never cached: a reload or unload would leave a stale pointer)
local function ds_export(name, ctype)
    if not cdefs() then return 'gone' end
    local ok, h = pcall(function() return ffi.C.GetModuleHandleA('dev_section.dll') end)
    if not ok or h == nil then return 'gone' end
    local okp, p = pcall(function() return ffi.C.GetProcAddress(h, name) end)
    if not okp or p == nil then return nil end
    return ffi.cast(ctype, p)
end

-- 0.3.0: the dev commands (and so this companion's command file) only when dev_section.cfg turns them on; an older DLL without the
-- export: off
local function dev_commands_on()
    local fn = ds_export('ds_dev_commands', 'int (*)(void)')
    if not fn or fn == 'gone' then return false end
    local okc, r = pcall(function() return fn() end)
    return okc and tonumber(r) == 1
end

local function hub_active()
    local fn = ds_export('ds_hub_active', 'int (*)(void)')
    if fn == 'gone' then return 'gone' end
    if not fn then return 'no export' end
    local okc, r = pcall(function() return fn() end)
    return okc and tonumber(r) or 0
end

-- HellForge's own Lua bridge (hellforge_lua.h): mod-lua.dev-section-lua.log and load_package
local hf_lib, hf_mod
local function hf_open()
    if hf_lib ~= nil then return end
    hf_lib = false
    if not module_loaded('hellforge_modloader.dll') then return end
    local ok, lib = pcall(ffi.load, 'hellforge_modloader.dll')
    if not ok then return end
    local info = ffi.new('DsHfLuaInfo')
    info.size = ffi.sizeof('DsHfLuaInfo')
    local ok2, r = pcall(function() return lib.hellforge_lua_info(info) end)
    if not ok2 or r ~= 1 then return end
    local ok3, m = pcall(function() return lib.hellforge_lua_mod('dev-section-lua') end)
    if ok3 and m ~= nil then hf_lib, hf_mod = lib, m end
end

local function log(text)
    local line = 'DSLUA ' .. text
    mod:log(line)
    if hf_lib then pcall(function() hf_lib.hellforge_lua_log(hf_mod, line) end) end
end

-- 16 hex digits -> uint64 cdata (the halves, so no precision is lost in a double)
local function u64(hex)
    local hi, lo = tonumber(hex:sub(1, 8), 16), tonumber(hex:sub(9, 16), 16)
    if not hi or not lo or #hex ~= 16 then return nil end
    return ffi.new('uint64_t', hi) * 4294967296 + lo
end

-- 2 resident, 1 loading, 0 refused / failed (with the reason), and the route that answered. Game packages go through
-- dev_section.dll's ds_pkg_ready (Backend w7d: 1 resident / 0 loading / -1 failed): HellForge's load_package refuses
-- packages outside its catalogue (run a93f85c0). load_package stays as the fallback, for mod-owned packages.
local function load_package(hex)
    local id = u64(hex)
    if not id then return 0, 'not a 16-digit hash', 'none' end
    local fn = ds_export('ds_pkg_ready', 'int (*)(uint64_t)')
    if fn and fn ~= 'gone' then
        local okc, r = pcall(function() return fn(id) end)
        r = okc and tonumber(r) or nil
        if r == 1 then return 2, '', 'ds_pkg_ready' end
        if r == 0 then return 1, '', 'ds_pkg_ready' end
        -- -2 = never requested (proposed to Backend); w7e answers -1 for both, so a manual package gets the hint on -1 too
        local hint = 'run the dev command pkgload ' .. hex .. ' first'
        if r == -2 then return 0, 'ds_pkg_ready answered -2: not requested; ' .. hint, 'ds_pkg_ready' end
        if r == -1 and MANUAL_PKGS[hex] then
            return 0, 'ds_pkg_ready answered -1: not requested (' .. hint .. ') or it failed', 'ds_pkg_ready'
        end
        return 0, okc and ('ds_pkg_ready answered ' .. tostring(r) .. ': failed') or 'the ds_pkg_ready call failed',
            'ds_pkg_ready'
    end
    local route = 'HellForge load_package (no ds_pkg_ready export; mod-owned packages only)'
    if not hf_lib then return 0, 'no ds_pkg_ready export and no HellForge Lua bridge', route end
    local ok, r = pcall(function() return hf_lib.hellforge_lua_load_package(hf_mod, id) end)
    if not ok then return 0, 'the call failed: ' .. tostring(r), route end
    local why = ''
    if r == 0 then pcall(function() why = ffi.string(hf_lib.hellforge_lua_last(hf_mod)) end) end
    return r, why, route
end

-- ---- the command file (read, then emptied) ----------------------------------------------------------------------
local cmd_path
local function command_path()
    if cmd_path then return cmd_path end
    local ok, tmp = pcall(os.getenv, 'TEMP')
    if ok and tmp and tmp ~= '' then cmd_path = tmp .. '\\' .. CMD_FILE return cmd_path end
    if cdefs() then
        local buf = ffi.new('char[520]')
        local n = ffi.C.GetTempPathA(520, buf)
        if n > 0 then cmd_path = ffi.string(buf, n) .. CMD_FILE end
    end
    return cmd_path
end

local function read_commands()
    local path = command_path()
    if not path then return nil end
    local ok_io, f = pcall(io.open, path, 'rb')
    if ok_io and f then
        local text = f:read('*a') or ''
        f:close()
        if text ~= '' then local w = io.open(path, 'wb') if w then w:close() end end
        return text
    end
    if ok_io or not cdefs() then return nil end -- io works, the file is absent
    -- no io in this Lua: kernel32 (read + write, share all, OPEN_EXISTING), then TRUNCATE_EXISTING
    local h = ffi.C.CreateFileA(path, 0xC0000000, 7, nil, 3, 0x80, nil)
    if h == nil or ffi.cast('intptr_t', h) == -1 then return nil end
    local buf, got = ffi.new('char[4096]'), ffi.new('unsigned long[1]')
    local text = ''
    if ffi.C.ReadFile(h, buf, 4095, got, nil) ~= 0 then text = ffi.string(buf, got[0]) end
    ffi.C.CloseHandle(h)
    if text ~= '' then
        local t = ffi.C.CreateFileA(path, 0x40000000, 7, nil, 5, 0x80, nil)
        if t ~= nil and ffi.cast('intptr_t', t) ~= -1 then ffi.C.CloseHandle(t) end
    end
    return text
end

-- ---- values as text ------------------------------------------------------------------------------------------------
local function show(v)
    local t = type(v)
    if t == 'number' then return string.format('%.3f', v) end
    if t == 'boolean' or t == 'nil' or t == 'string' then return tostring(v) end
    local okv, x, y, z = pcall(function() return G('Vector3').to_elements(v) end)
    if okv and x then return string.format('(%.3f %.3f %.3f)', x, y, z) end
    if t == 'table' then
        local parts = {}
        for i = 1, #v do parts[#parts + 1] = show(v[i]) end
        return '{' .. table.concat(parts, ' ') .. '}'
    end
    return t
end

-- 0.1.6 (the Tester B2): a finite number only (LuaJIT's tonumber takes nan / inf / hex); compares are numeric
local function finite(v) return type(v) == 'number' and v == v and math.abs(v) < math.huge end
local function num(t)
    if type(t) ~= 'string' or not t:match('^[-+]?[%d%.]+[eE]?[-+]?%d*$') or t:match('^[-+]?0[xX]') then return nil end
    local v = tonumber(t)
    return finite(v) and v or nil
end
local function elems(v)
    if type(v) == 'number' then return {v} end
    local ok, x, y, z = pcall(function() return G('Vector3').to_elements(v) end)
    if ok and x then return {x, y, z} end
    return nil
end
local function same(a, b)
    local ea, eb = elems(a), elems(b)
    if ea and eb then
        if #ea ~= #eb then return false end
        for i = 1, #ea do if not (finite(ea[i]) and finite(eb[i]) and math.abs(ea[i] - eb[i]) < 1e-3) then return false end end
        return true
    end
    return show(a) == show(b)
end

local function world()
    local ok, w = pcall(function() return G('Application').main_world() end)
    return ok and w or nil
end

-- ---- the shading environment ---------------------------------------------------------------------------------------
local function call(c, name, ...)
    local ok, a = pcall(function(...) return c[name](c, ...) end, ...)
    if ok then return true, a end
    local g = G('ShadingEnvironmentBlendComponent')
    if g and g[name] then
        local ok2, a2 = pcall(g[name], c, ...)
        if ok2 then return true, a2 end
    end
    return false
end

local function component()
    local w = world()
    local ok, c = pcall(function() return G('EntityManager').shading_environment_blend_component(w) end)
    if w and ok and c then return c, w end
    return nil, w
end

local key_form -- 'string' or 'table': the form get_property answered (GUESS which)
local function get(c, inst, key)
    local forms = key_form == 'table' and {'table', 'string'} or {'string', 'table'}
    for _, form in ipairs(forms) do
        local ok, v = call(c, 'get_property', inst, form == 'table' and {key} or key)
        if ok and v ~= nil then key_form = key_form or form return v end
    end
    return nil
end

local function set(c, inst, key, value)
    return (call(c, 'set_property', inst, key_form == 'table' and {key} or key, value))
end

local function instances_of(c, e)
    local ok, list = call(c, 'instances', e)
    if not ok or list == nil then return {} end
    return type(list) == 'table' and list or {list}
end

local function entity_name(e)
    local ok, n = pcall(function() return G('EntityManager').debug_name(e) end)
    return ok and n ~= nil and tostring(n) ~= '' and tostring(n) or tostring(e)
end

-- Run a93f85c0: all 20 ship instances answered priority 0, opacity 0 and no ENV key. GUESS: the blend component's
-- properties are the component's own fields (its environment resource, shape, weight...), not the environment's
-- exposure; and opacity 0 = inactive overlays, with the night coming from the world's default shading environment.
-- The survey tries the component-field names and the whole-table forms, and logs only what answers.
local PROP_KEYS = {'shading_environment', 'shading_environment_resource', 'environment', 'resource', 'settings',
    'mapping', 'priority', 'opacity', 'weight', 'blend', 'blend_mode', 'blend_type', 'shape', 'radius', 'falloff',
    'inner_radius', 'outer_radius', 'enabled', 'global', 'is_global', 'volume', 'data', 'name'}
local NESTED = {{'shading_environment', 'exposure'}, {'settings', 'exposure'}, {'data', 'exposure'}}

local function table_text(t)
    local parts, n = {}, 0
    for k, v in pairs(t) do
        n = n + 1
        if n <= 20 then parts[#parts + 1] = tostring(k) .. '=' .. show(v) end
    end
    return string.format('table of %d: %s', n, table.concat(parts, ', '))
end

local function value_text(v) if type(v) == 'table' and v.kind == nil then return table_text(v) end return show(v) end

local function prop_survey(c, ents, tag)
    local counts, raw_shown, n = {}, 0, 0
    for _, e in ipairs(ents) do
        local function packn(...) return {n = select('#', ...), ...} end
        local okr, packed = pcall(function() return packn(c.instances(c, e)) end)
        if not okr then
            local gc = G('ShadingEnvironmentBlendComponent')
            okr, packed = pcall(function() return packn(gc.instances(c, e)) end)
        end
        if okr and packed.n > 0 and packed[1] ~= nil and not (type(packed[1]) == 'table' and #packed[1] == 0) then
            if raw_shown < 3 then
                raw_shown = raw_shown + 1
                log(string.format('ENVPROPS %s: instances(entity %s) returned %d value(s): %s (type %s)', tag,
                    entity_name(e), packed.n, value_text(packed[1]), type(packed[1])))
            end
            for _, inst in ipairs(type(packed[1]) == 'table' and packed[1] or {packed[1]}) do
                n = n + 1
                local parts = {}
                for _, key in ipairs(PROP_KEYS) do
                    for _, form in ipairs({key, {key}}) do
                        local ok, v = call(c, 'get_property', inst, form)
                        if ok and v ~= nil then
                            local label = type(form) == 'table' and ('{' .. key .. '}') or key
                            parts[#parts + 1] = label .. '=' .. value_text(v)
                            counts[label] = (counts[label] or 0) + 1
                            break
                        end
                    end
                end
                for _, path in ipairs(NESTED) do
                    local ok, v = call(c, 'get_property', inst, path)
                    if ok and v ~= nil then
                        local label = '{' .. table.concat(path, ',') .. '}'
                        parts[#parts + 1] = label .. '=' .. value_text(v)
                        counts[label] = (counts[label] or 0) + 1
                    end
                end
                if n <= 3 then
                    for _, form in ipairs({'no key', 'empty table'}) do
                        local ok, v
                        if form == 'no key' then ok, v = call(c, 'get_property', inst) else ok, v = call(c, 'get_property', inst, {}) end
                        parts[#parts + 1] = form .. ': ' .. (ok and value_text(v) or 'error')
                    end
                end
                if #parts > 0 then log(string.format('ENVPROPS %s: instance %d (%s): %s', tag, n, type(inst), table.concat(parts, '; '))) end
            end
        end
    end
    local keys = {}
    for k, v in pairs(counts) do keys[#keys + 1] = k .. ' on ' .. v end
    table.sort(keys)
    log(string.format('ENVPROPS %s: %d instances surveyed; answered: %s', tag, n, #keys > 0 and table.concat(keys, ', ') or 'nothing'))
end

local ship_insts = {}  -- the ship's own instances (envset's are never in here)
local base = {}        -- base[inst][key] = the value at the first record
local touched = {}     -- touched[inst][key] = true once a step wrote it
local ours = {}        -- ours[inst] = true for the instances envset made

local function env_probe(tag)
    local c, w = component()
    if not c then log('ENV ' .. tag .. ': no blend component (main_world or the component call failed)') return end
    local okl, ents = pcall(function() return G('World').entities(w) end)
    ents = okl and type(ents) == 'table' and ents or {}
    local n, first = 0, next(base) == nil
    if first then ship_insts = {} end
    for _, e in ipairs(ents) do
        for _, inst in ipairs(instances_of(c, e)) do
            n = n + 1
            local parts = {}
            if first and not ours[inst] then ship_insts[#ship_insts + 1] = inst base[inst] = {} end
            for _, key in ipairs(ENV_KEYS) do
                local v = get(c, inst, key)
                if v ~= nil then
                    parts[#parts + 1] = key .. '=' .. show(v)
                    if first and base[inst] then base[inst][key] = v end
                end
            end
            local _, pr = call(c, 'priority', inst)
            local _, op = call(c, 'opacity', inst)
            log(string.format('ENV %s: instance %d (entity %s%s): priority %s, opacity %s, key form %s: %s', tag, n,
                entity_name(e), ours[inst] and ', ours' or '', show(pr), show(op), tostring(key_form),
                #parts > 0 and table.concat(parts, ', ') or 'no property answered'))
        end
    end
    local answered = 0
    for _, inst in ipairs(ship_insts) do if next(base[inst]) then answered = answered + 1 end end
    log(string.format('ENV %s: %d entities, %d shading-environment instances%s', tag, #ents, n,
        first and string.format(' (the baseline: %d of %d answer an ENV key%s)', answered, #ship_insts,
        answered == 0 and '; the steps have nothing to work from' or '') or ''))
    if tag == 'ship arrival' or tag == 'asked' then prop_survey(c, ents, tag) end
end

-- one environment step: write each {inst, key, value}, read back, then a held / CHANGED line 1 s later
local function apply(label, writes)
    local c = component()
    if not c then log(label .. ': FAIL (no blend component)') return end
    if #writes == 0 then log(label .. ': FAIL (no instance has that value; run probe)') return end
    local good = 0
    for _, wr in ipairs(writes) do
        local before = get(c, wr.inst, wr.key)
        touched[wr.inst] = touched[wr.inst] or {}
        touched[wr.inst][wr.key] = true
        local wrote = set(c, wr.inst, wr.key, wr.value)
        local now = get(c, wr.inst, wr.key)
        local ok = wrote and same(now, wr.value)
        if ok then good = good + 1 end
        log(string.format('%s: %s before %s, baseline %s, asked %s, reads %s -> %s', label, wr.key, show(before),
            show(base[wr.inst][wr.key]), show(wr.value), show(now), ok and 'OK' or 'FAIL'))
        hd2.after(1.0, function()
            local later = get(c, wr.inst, wr.key)
            log(string.format('%s: %s 1 s later reads %s -> %s', label, wr.key, show(later),
                same(later, wr.value) and 'held' or 'CHANGED (the game sets it again?)'))
        end)
    end
    log(string.format('%s: %d of %d values OK', label, good, #writes))
end

local function scaled(v, x)
    if type(v) == 'number' then return v * x end
    local ok, a, b, d = pcall(function() return G('Vector3').to_elements(v) end)
    if ok and a then return G('Vector3')(a * x, b * x, d * x) end
    return nil
end

local function writes_for(keys_of, value_of)
    local list = {}
    for _, inst in ipairs(ship_insts) do
        local key = keys_of(base[inst])
        if key and base[inst][key] ~= nil then
            local v = value_of(base[inst][key])
            if v ~= nil then list[#list + 1] = {inst = inst, key = key, value = v} end
        end
    end
    return list
end

-- the ambient: an intensity scalar if the instance has one, else the tint itself
local function ambient_key(b)
    for _, k in ipairs({'baked_diffuse_tint_intensity', 'baked_diffuse_intensity', 'baked_diffuse_tint'}) do
        if b[k] ~= nil then return k end
    end
end

local function auto_exposure_on(b) return b.exposure_auto_enabled == true or b.exposure_auto_enabled == 1 end

local function restore(why)
    local c = component()
    local total, back = 0, 0
    for inst, keys in pairs(touched) do
        for key in pairs(keys) do
            total = total + 1
            if c then set(c, inst, key, base[inst][key]) end
            if c and same(get(c, inst, key), base[inst][key]) then back = back + 1 end
        end
    end
    touched = {}
    if total > 0 then log(string.format('restore (%s): %d of %d values back to the baseline (read back) -> %s', why,
        back, total, back == total and 'OK' or 'FAIL')) end
end

-- ---- the sun (directional_light_2): read, and try to set it ------------------------------------------------------
-- GUESS convention: the direction is where the light travels (pointing down), so the sun itself is at -dir; elevation
-- above the horizon, azimuth 0 = +y, 90 = +x. The read line shows the ship's own sun in these terms to check it.
local function sun_key(c, inst, keys)
    for _, k in ipairs(keys) do
        if base[inst][k] == nil and not (touched[inst] and touched[inst][k]) then base[inst][k] = get(c, inst, k) end
        if base[inst][k] ~= nil then return k end
    end
end

local function elev_azim(v)
    local ok, x, y, z = pcall(function() return G('Vector3').to_elements(v) end)
    if not ok or not x then return nil end
    local n = math.sqrt(x * x + y * y + z * z)
    if n < 1e-6 then return nil end
    x, y, z = -x / n, -y / n, -z / n
    return math.deg(math.asin(z)), (math.deg(math.atan2(x, y)) + 360) % 360
end

local function sun_read(c)
    local n = 0
    for i, inst in ipairs(ship_insts) do
        local dk, ck = sun_key(c, inst, SUN_DIR_KEYS), sun_key(c, inst, SUN_COLOR_KEYS)
        if dk or ck then
            n = n + 1
            local d = dk and get(c, inst, dk)
            local e, a = elev_azim(d)
            log(string.format('SUN instance %d: %s=%s%s, %s=%s', i, tostring(dk), show(d),
                e and string.format(' (sun at elevation %.1f, azimuth %.1f)', e, a) or '', tostring(ck),
                show(ck and get(c, inst, ck))))
        end
    end
    if n == 0 then log('SUN: FAIL (no instance answers a sun direction or colour; tried ' .. table.concat(SUN_DIR_KEYS, ' ')
        .. ' / ' .. table.concat(SUN_COLOR_KEYS, ' ') .. ')') end
    return n
end

local function sun_set(label, elev, azim, rgb, x)
    local c = component()
    if not c then log(label .. ': FAIL (no blend component)') return end
    local re, ra = math.rad(elev), math.rad(azim)
    local tx, ty, tz = math.cos(re) * math.sin(ra), math.cos(re) * math.cos(ra), math.sin(re)
    local writes = {}
    for _, inst in ipairs(ship_insts) do
        local dk = sun_key(c, inst, SUN_DIR_KEYS)
        if dk then writes[#writes + 1] = {inst = inst, key = dk, value = G('Vector3')(-tx, -ty, -tz)} end
        local ck = sun_key(c, inst, SUN_COLOR_KEYS)
        if ck and (rgb or x ~= 1) then
            local ok, br, bg, bb = pcall(function() return G('Vector3').to_elements(base[inst][ck]) end)
            local scale = (ok and br and math.max(br, bg, bb) or 1) * x
            local col = rgb or (ok and br and {br / math.max(br, bg, bb, 1e-6), bg / math.max(br, bg, bb, 1e-6),
                bb / math.max(br, bg, bb, 1e-6)}) or {1, 1, 1}
            writes[#writes + 1] = {inst = inst, key = ck, value = G('Vector3')(col[1] * scale, col[2] * scale, col[3] * scale)}
        end
    end
    if #writes == 0 then
        log(label .. ': FAIL (no instance answers a sun direction or colour, so the sun cannot be set from here)')
        return
    end
    apply(label, writes)
end

-- ---- envset: a sky / environment over the ship's ------------------------------------------------------------------
local env = nil -- the one active: {name, sky, state, pkgs, entity, insts, se, gen, t, tod, prio}
local gen = 0
local se_applies = 0 -- every ShadingEnvironment.apply we make (the resource route's read-back after a destroy)
local function apply_se(se)
    se_applies = se_applies + 1
    return pcall(function() return G('ShadingEnvironment').apply(se) end)
end

local function ship_exposure(c)
    local vals, got = {}, 0
    for _, inst in ipairs(ship_insts) do
        local v = c and get(c, inst, 'exposure')
        if v ~= nil then got = got + 1 vals[#vals + 1] = show(v) end
    end
    if got == 0 then return string.format('exposure: nothing read (nil on all %d instances; see ENVPROPS)', #ship_insts) end
    return string.format('exposure %s (%d of %d read)', table.concat(vals, ' '), got, #ship_insts)
end

local function own_readback(tag, e)
    local c = component()
    if not c or not e then return end
    if e.se then
        local parts = {}
        for _, k in ipairs({'exposure', 'skydome_intensity'}) do
            local ok, v = pcall(function() return G('ShadingEnvironment').scalar(e.se, k) end)
            if ok then parts[#parts + 1] = k .. '=' .. show(v) end
        end
        log(string.format('ENVSET %s %s: resource route, our environment %s; the ship\'s %s (see the grab: no fade or '
            .. 'priority on this route)', e.name, tag, #parts > 0 and table.concat(parts, ' ') or 'answers nothing',
            ship_exposure(c)))
        return
    end
    for i, inst in ipairs(e.insts) do
        local _, op = call(c, 'opacity', inst)
        local _, pr = call(c, 'priority', inst)
        local held = same(op, e.opacity) and same(pr, e.prio)
        log(string.format('ENVSET %s %s: instance %d opacity %s (asked %s), priority %s (asked %s) -> %s', e.name, tag, i,
            show(op), show(e.opacity), show(pr), show(e.prio), held and (tag == 'faded in' and 'OK' or 'held')
            or (tag == 'faded in' and 'FAIL' or 'CHANGED')))
    end
end

local function after_fade(e)
    if env ~= e then return end
    own_readback('faded in', e)
    env_probe('envset after')
    for _, t in ipairs({1, 30}) do
        hd2.after(t, function() if env == e then own_readback(t .. ' s later', e) end end)
    end
end

local function set_tod(c, e)
    if not e.tod then return end
    local tod = tonumber(e.tod) or e.tod
    log('ENVSET ' .. e.name .. ': no time-of-day call in the game\'s Lua list (hd2.py lua); trying the property '
        .. '"time_of_day" on our instance (GUESS key)')
    for i, inst in ipairs(e.insts) do
        local before = get(c, inst, 'time_of_day')
        local wrote = set(c, inst, 'time_of_day', tod)
        local now = get(c, inst, 'time_of_day')
        log(string.format('ENVSET %s: time_of_day instance %d before %s, asked %s, reads %s -> %s', e.name, i,
            show(before), show(tod), show(now), wrote and same(now, tod) and 'OK' or 'FAIL'))
    end
end

local function spawn(e)
    local c, w = component()
    env_probe('envset before')
    if e.sky.resource then
        local ok, se = pcall(function() return G('World').create_shading_environment(w, e.sky.resource) end)
        if not ok or se == nil then log('ENVSET ' .. e.name .. ': World.create_shading_environment FAIL (' .. tostring(se) .. ')') env = nil return end
        e.se = se
        e.applies0 = se_applies
        local oka, err = apply_se(se)
        log(string.format('ENVSET %s: World.create_shading_environment(%s) -> %s; ShadingEnvironment.apply %s', e.name,
            e.sky.resource, tostring(se), oka and 'OK (applied again each tick while it is on)' or ('FAIL ' .. tostring(err))))
        e.state = 'on'
        after_fade(e)
        return
    end
    local ok, ent = pcall(function() return G('EntityManager').spawn(w, e.sky.path, G('Vector3')(0, 0, 0)) end)
    if not ok or ent == nil then
        log('ENVSET ' .. e.name .. ': EntityManager.spawn(' .. e.sky.path .. ') FAIL (' .. tostring(ent) .. ')')
        env = nil
        return
    end
    e.entity = ent
    e.insts = c and instances_of(c, ent) or {}
    if #e.insts == 0 then
        log('ENVSET ' .. e.name .. ': spawned entity ' .. tostring(ent) .. ' but it has no blend instance -> FAIL '
            .. '(kept until envclear: a skybox effect may still show)')
        e.state = 'on'
        return
    end
    local top = 0
    for _, inst in ipairs(ship_insts) do
        local okp, p = call(c, 'priority', inst)
        if okp and type(p) == 'number' and p > top then top = p end
    end
    e.prio = top + 10
    for i, inst in ipairs(e.insts) do
        ours[inst] = true
        local _, pr = call(c, 'priority', inst)
        local _, op = call(c, 'opacity', inst)
        local parts = {}
        for _, key in ipairs(ENV_KEYS) do
            local v = get(c, inst, key)
            if v ~= nil then parts[#parts + 1] = key .. '=' .. show(v) end
        end
        call(c, 'set_priority', inst, e.prio)
        call(c, 'set_opacity', inst, 0)
        log(string.format('ENVSET %s: spawned entity %s, instance %d: priority %s -> %s, opacity %s -> 0, then a %s s '
            .. 'fade to %s: %s', e.name, tostring(ent), i, show(pr), show(e.prio), show(op), show(FADE_TIME), show(e.opacity),
            #parts > 0 and table.concat(parts, ', ') or 'no property answered'))
    end
    set_tod(c, e)
    e.state = 'fading'
    for s = 1, FADE_STEPS do
        hd2.after(FADE_TIME * s / FADE_STEPS, function()
            if env ~= e then return end
            local cc = component()
            if cc then for _, inst in ipairs(e.insts) do call(cc, 'set_opacity', inst, e.opacity * s / FADE_STEPS) end end
            if s == FADE_STEPS then e.state = 'on' after_fade(e) end
        end)
    end
end

-- each tick while loading: ask again for every package not yet resident
local function load_step(e)
    local all = true
    for _, p in ipairs(e.pkgs) do
        if p.state ~= 2 then
            local r, why, route = load_package(p.hex)
            if r ~= p.state then
                log(string.format('ENVSET %s: package %s %s via %s%s', e.name, p.hex,
                    r == 2 and 'resident' or r == 1 and 'loading' or 'REFUSED', route, why ~= '' and (' (' .. why .. ')') or ''))
            end
            p.state = r
            if r ~= 2 then all = false end
            if r == 0 then
                log('ENVSET ' .. e.name .. ': FAIL (package ' .. p.hex .. ' failed or was refused; nothing spawned)')
                env = nil
                return
            end
        end
    end
    if all then spawn(e) return end
    e.t = e.t + 0.5
    if e.t >= LOAD_TIMEOUT then log('ENVSET ' .. e.name .. ': FAIL (packages not resident in ' .. LOAD_TIMEOUT .. ' s)') env = nil end
end

local function env_clear(why)
    local e = env
    if not e then return end
    env = nil
    local c, w = component()
    if e.se then
        local ok = pcall(function() return G('World').destroy_shading_environment(w, e.se) end)
        e.se = nil -- the tick's apply stops here (it only applies env.se while env is set)
        local at = se_applies
        log(string.format('ENVCLEAR %s (%s): World.destroy_shading_environment -> %s; ShadingEnvironment.apply called %d '
            .. 'times while it was on, stopped now', e.name, why, ok and 'OK' or 'FAIL', at - e.applies0))
        -- read back without touching the destroyed handle: no apply since, and the ship's own exposure now
        hd2.after(1.0, function()
            log(string.format('ENVCLEAR %s 1 s later: %d apply calls since the destroy -> %s; the ship\'s %s', e.name,
                se_applies - at, se_applies == at and 'gone' or 'STILL APPLIED', ship_exposure(component())))
        end)
    elseif e.entity then
        local ok = pcall(function() return G('EntityManager').destroy(e.entity) end)
        local left = c and #instances_of(c, e.entity) or 0
        for _, inst in ipairs(e.insts or {}) do ours[inst] = nil end
        log(string.format('ENVCLEAR %s (%s): EntityManager.destroy -> %s; its instances now %d -> %s', e.name, why,
            ok and 'called' or 'FAIL', left, ok and left == 0 and 'OK' or 'FAIL'))
    else
        log(string.format('ENVCLEAR %s (%s): stopped while loading; nothing was spawned', e.name, why))
    end
    -- the ship's own instances: envset never writes them, so they must read as the baseline
    if c then
        local total, as = 0, 0
        for _, inst in ipairs(ship_insts) do
            for key, v in pairs(base[inst]) do
                if not (touched[inst] and touched[inst][key]) then
                    total = total + 1
                    if same(get(c, inst, key), v) then as = as + 1 end
                end
            end
        end
        log(string.format('ENVCLEAR: the ship\'s environment %d of %d values as the baseline -> %s; %s', as, total,
            total == 0 and 'UNKNOWN (nothing was read at the baseline)' or as == total and 'OK' or 'CHANGED', #(e.pkgs or {}) > 0 and 'its packages stay held for the session '
            .. '(the bridge has no unload; nothing references them now)' or 'no package was loaded'))
    end
end

local function env_set(name, args)
    local sky = SKIES[name]
    if not sky then
        if not name:find('/') then
            log('envset: unknown "' .. name .. '" (gloom | fire_storm | illuminate_rift_other_planet | midday | '
                .. 'weather_settings [tod] | an entity path [package hashes])')
            return
        end
        -- an entity path: 16-digit hashes are its packages, a short number its opacity
        local pkgs, rest = {}, {}
        for _, a in ipairs(args) do if #a == 16 and a:match('^%x+$') then pkgs[#pkgs + 1] = a else rest[#rest + 1] = a end end
        sky = {path = name, packages = pkgs}
        args = rest
    end
    local tod = nil
    if name == 'weather_settings' then tod = table.remove(args, 1) end
    local opacity = 1
    if args[1] then
        opacity = tonumber(args[1])
        if not opacity or opacity <= 0 or opacity > 1 then
            log('envset: the opacity must be a number in (0, 1], got "' .. args[1] .. '"')
            return
        end
    end
    if env then env_clear('replaced') end
    if next(base) == nil then env_probe('baseline') end
    gen = gen + 1
    local e = {name = name, sky = sky, state = 'loading', pkgs = {}, t = 0, gen = gen, insts = {},
        tod = tod, opacity = opacity}
    for _, hex in ipairs(sky.packages) do e.pkgs[#e.pkgs + 1] = {hex = hex, state = -1} end
    env = e
    log(string.format('ENVSET %s: %s, %d package(s) to load first, opacity %s%s', name, sky.resource and
        ('resource ' .. sky.resource) or ('entity ' .. sky.path), #e.pkgs, show(opacity),
        e.tod and (', time of day ' .. e.tod) or ''))
    load_step(e)
end

-- ---- lights --------------------------------------------------------------------------------------------------------
local found = {}  -- {unit, index, light, dist, name} from the last scan
local saved = {}  -- saved[light] = the settings before our first change
local light_base -- 1 or 0: the index base Unit.light answered with (GUESS: 1)

local function unit_name(u)
    for _, f in ipairs({'debug_name', 'name_hash', 'id_string'}) do
        local ok, v = pcall(function() return G('Unit')[f](u) end)
        if ok and v ~= nil then return tostring(v) end
    end
    return tostring(u)
end

local function light_of(u, i)
    local order = light_base == 0 and {0, 1} or {1, 0}
    for _, b in ipairs(order) do
        local ok, l = pcall(function() return G('Unit').light(u, i - 1 + b) end)
        if ok and l ~= nil then light_base = b return l end
    end
    return nil
end

local GETTERS = {'type', 'intensity', 'color', 'falloff_start', 'falloff_end', 'casts_shadows', 'baked', 'spot_angle_end'}
local function light_state(l)
    local s = {}
    for _, g in ipairs(GETTERS) do
        local ok, v = pcall(function() return G('Light')[g](l) end)
        if ok then s[g] = v end
    end
    return s
end

local function state_text(s)
    local parts = {}
    for _, g in ipairs(GETTERS) do if s[g] ~= nil then parts[#parts + 1] = g .. '=' .. show(s[g]) end end
    return table.concat(parts, ' ')
end

local function scan(radius)
    found = {}
    local w = world()
    local p = nil
    local okp, pl = pcall(function() return hd2.local_player() end)
    if okp and pl then local ok2, pos = pcall(function() return pl:position() end) if ok2 then p = pos end end
    if not w then log('LIGHTS: FAIL (no main world)') return end
    local oku, units = pcall(function() return G('World').units(w) end)
    if not oku or type(units) ~= 'table' then log('LIGHTS: FAIL (World.units unavailable)') return end
    local with = 0
    for _, u in ipairs(units) do
        local okn, n = pcall(function() return G('Unit').num_lights(u) end)
        if okn and type(n) == 'number' and n > 0 then
            with = with + 1
            local d = nil
            if p then
                local okw, x, y, z = pcall(function() return G('Vector3').to_elements(G('Unit').world_position(u, 1)) end)
                if okw and x then d = math.sqrt((x - p.x) ^ 2 + (y - p.y) ^ 2 + (z - p.z) ^ 2) end
            end
            if d == nil or d <= radius then
                for i = 1, n do
                    local l = light_of(u, i)
                    if l then
                        found[#found + 1] = {unit = u, index = i, light = l, dist = d, name = unit_name(u)}
                        log(string.format('LIGHTS unit %s, light %d of %d, %s: %s', found[#found].name, i, n,
                            d and string.format('%.1f m', d) or 'distance unknown', state_text(light_state(l))))
                    else
                        log(string.format('LIGHTS unit %s, light %d of %d: Unit.light gave nothing', unit_name(u), i, n))
                    end
                end
            end
        end
    end
    log(string.format('LIGHTS within %d m%s: %d lights listed (%d units in the world, %d with lights)', radius,
        p and '' or ' (no player position: every unit with lights)', #found, #units, with))
end

local function vec(c) local ok, v = pcall(function() return G('Vector3')(c[1], c[2], c[3]) end) return ok and v or nil end

local function light_on(intensity, range)
    if #found == 0 then scan(DEFAULT_RADIUS) end
    local ok_n, fail_n = 0, 0
    for k, f in ipairs(found) do
        local l = f.light
        local before = light_state(l)
        if not saved[l] then saved[l] = before end
        local steps = {
            {'set_enabled', true}, {'set_baked', false}, {'set_intensity', intensity}, {'set_falloff_end', range},
            {'set_color', vec(WARM)}, {'set_casts_shadows', false}}
        local refused = {}
        for _, s in ipairs(steps) do
            local okc = s[2] ~= nil and pcall(function() return G('Light')[s[1]](l, s[2]) end)
            if not okc then refused[#refused + 1] = s[1] end
        end
        local after = light_state(l)
        local good = after.intensity ~= nil and math.abs(after.intensity - intensity) < 1e-3
            and after.falloff_end ~= nil and math.abs(after.falloff_end - range) < 1e-3
            and after.baked == false and after.casts_shadows == false and after.color ~= nil and same(after.color, vec(WARM))
        if good then ok_n = ok_n + 1 else fail_n = fail_n + 1 end
        log(string.format('LIGHTON %d (unit %s light %d): before %s | after %s%s -> %s', k, f.name, f.index, state_text(before),
            state_text(after), #refused > 0 and (' | refused: ' .. table.concat(refused, ' ')) or '', good and 'OK' or 'FAIL'))
        hd2.after(1.0, function()
            local later = light_state(l)
            local held = later.intensity ~= nil and math.abs(later.intensity - intensity) < 1e-3
                and later.color ~= nil and same(later.color, vec(WARM))
            log(string.format('LIGHTON %d 1 s later: intensity %s, falloff_end %s, color %s -> %s', k, show(later.intensity),
                show(later.falloff_end), show(later.color), held and 'held' or 'CHANGED (the game sets it again?)'))
        end)
    end
    log(string.format('LIGHTON intensity %s, range %s m, warm colour, no shadows, realtime: %d OK, %d FAIL of %d lights',
        show(intensity), show(range), ok_n, fail_n, #found))
end

local function light_restore(why)
    local total, back = 0, 0
    for l, s in pairs(saved) do
        total = total + 1
        local sets = {{'set_intensity', s.intensity}, {'set_falloff_end', s.falloff_end}, {'set_color', s.color},
            {'set_casts_shadows', s.casts_shadows}, {'set_baked', s.baked}}
        for _, st in ipairs(sets) do
            if st[2] ~= nil then pcall(function() return G('Light')[st[1]](l, st[2]) end) end
        end
        local now = light_state(l)
        if state_text(now) == state_text(s) then back = back + 1 end
    end
    saved = {}
    if total > 0 then log(string.format('LIGHTRESTORE (%s): %d of %d lights read back as before -> %s (set_enabled is '
        .. 'left on: the game has no getter for it)', why, back, total, back == total and 'OK' or 'FAIL')) end
end

-- ---- the hub wind -------------------------------------------------------------------------------------------------
-- `wind dx dy speed [gust]`: a steady wind on the world's "wind" vector field (cloth, flags, dust and particles sample
-- it, GUESS for cloth), on a slow 0.4..1.0 curve with short gusts on top (gust = their extra strength, default 0.6).
-- Read back once a second at the player with VectorField.evaluate: logged on a change (held / zero) and every 10 s.
local wind = nil -- {vf, id, dx, dy, speed, gust, t, burst_at, burst_end, check_t, report_t, last, n}

local function wind_velocity(w, factor) return G('Vector3')(w.dx * w.speed * factor, w.dy * w.speed * factor, 0) end

local function wind_sample(w)
    local p = nil
    local okp, pl = pcall(function() return hd2.local_player() end)
    if okp and pl then local ok2, pos = pcall(function() return pl:position() end) if ok2 then p = pos end end
    local at = p and G('Vector3')(p.x, p.y, p.z) or G('Vector3')(0, 0, 0)
    local ok, v = pcall(function() return G('VectorField').evaluate(w.vf, at) end)
    if not ok then return nil, 'evaluate failed: ' .. tostring(v) end
    local okv, x, y, z = pcall(function() return G('Vector3').to_elements(v) end)
    if not okv or not x then return nil, 'evaluate gave ' .. show(v) end
    -- GUESS: evaluate gives the field's value at the point; if it gives the moved point, the difference is the wind
    local px, py, pz = 0, 0, 0
    if p then px, py, pz = p.x, p.y, p.z end
    local m = math.sqrt(x * x + y * y + z * z)
    local dm = math.sqrt((x - px) ^ 2 + (y - py) ^ 2 + (z - pz) ^ 2)
    return math.min(m, dm), string.format('(%.2f %.2f %.2f)', x, y, z)
end

-- the gust curve: a slow 0.4..1.0 swell (period ~11 s) and a short gust every 4-8 s (~1.5 s, +gust)
local function wind_factor(w)
    local slow = 0.7 + 0.3 * math.sin(w.t * 2 * math.pi / 11)
    if w.t >= w.burst_at then w.burst_end = w.t + 1.5 w.burst_at = w.t + 4 + 4 * math.random() end
    local burst = 0
    if w.t < w.burst_end then burst = w.gust * math.sin(math.pi * (1 - (w.burst_end - w.t) / 1.5)) end
    return slow * (1 + burst)
end

local function wind_off(why)
    local w = wind
    if not w then return end
    wind = nil
    local ok, err = pcall(function() return G('VectorField').remove(w.vf, w.id) end)
    local m, txt = wind_sample(w)
    log(string.format('WIND off (%s): VectorField.remove(%s) -> %s; at the player now %s -> %s', why, tostring(w.id),
        ok and 'called' or ('FAIL ' .. tostring(err)), tostring(txt), m and (m < 0.01 and 'zero (gone)' or 'STILL BLOWING')
        or 'unread'))
end

local function wind_on(dx, dy, speed, gust)
    local r, why, route = load_package(WIND_PKG)
    if r ~= 2 then
        log(string.format('WIND: FAIL (package %s %s via %s%s)', WIND_PKG, r == 1 and 'still loading: send wind again'
            or 'not there', route, why ~= '' and (': ' .. why) or ''))
        return
    end
    if wind then wind_off('replaced') end
    local n = math.sqrt(dx * dx + dy * dy)
    if n < 1e-6 then log('WIND: FAIL (the direction is zero)') return end
    local w = {dx = dx / n, dy = dy / n, speed = speed, gust = gust, t = 0, burst_at = 3, burst_end = 0, check_t = 0,
        report_t = 0, last = nil}
    local okw, vf = pcall(function() return G('World').vector_field(world(), 'wind') end)
    if not okw or vf == nil then log('WIND: FAIL (World.vector_field(world, "wind"): ' .. tostring(vf) .. ')') return end
    w.vf = vf
    local oka, id = pcall(function() return G('VectorField').add(vf, WIND_EFFECT, {velocity = wind_velocity(w, 1)}, {}) end)
    if not oka or id == nil then log('WIND: FAIL (VectorField.add: ' .. tostring(id) .. ')') return end
    w.id = id
    wind = w
    local m, txt = wind_sample(w)
    log(string.format('WIND on: direction (%.2f %.2f), speed %s, gust +%s; VectorField.add -> id %s; at the player %s -> %s',
        w.dx, w.dy, show(speed), show(gust), tostring(id), tostring(txt), m and (m >= 0.01 and 'OK' or 'FAIL (zero)')
        or 'FAIL (unread)'))
end

-- the default wind, once per hub visit: waits for the package (quietly, one line), then starts
local wind_auto = nil -- {t, said, done} for this visit; nil off the hub
local function wind_auto_step(dt)
    local a = wind_auto
    if not a or a.done then return end
    local r, why, route = load_package(WIND_PKG)
    if r == 2 then
        a.done = true
        log('WIND default: effects_mission resident (' .. route .. '): the hub wind starts (wind off to stop it)')
        wind_on(WIND_AUTO.dx, WIND_AUTO.dy, WIND_AUTO.speed, WIND_AUTO.gust)
        return
    end
    a.t = a.t + dt
    if not a.said then
        a.said = true
        log(string.format('WIND default: waiting for effects_mission (%s via %s%s)', r == 1 and 'loading' or 'not there',
            route, why ~= '' and (': ' .. why) or ''))
    end
    if r == 0 and why:find('failed', 1, true) or a.t >= WIND_AUTO_WAIT then
        a.done = true
        log(string.format('WIND default: FAIL (effects_mission not resident after %.0f s%s): no hub wind this visit', a.t,
            why ~= '' and ('; ' .. why) or ''))
    end
end

hd2.every(WIND_STEP, function()
    local w = wind
    if not w then return end
    w.t = w.t + WIND_STEP
    local f = wind_factor(w)
    local ok, err = pcall(function() return G('VectorField').change(w.vf, w.id, WIND_EFFECT, {velocity = wind_velocity(w, f)}, {}) end)
    if not ok then
        log('WIND: VectorField.change failed (' .. tostring(err) .. '): the wind is taken off')
        wind_off('change failed')
        return
    end
    if w.t - w.check_t >= 1 then
        w.check_t = w.t
        local m, txt = wind_sample(w)
        local state = m and (m >= 0.01 and 'held' or 'zero') or 'unread'
        if state ~= w.last or w.t - w.report_t >= 10 then
            w.last, w.report_t = state, w.t
            log(string.format('WIND %.0f s: factor %.2f, at the player %s -> %s', w.t, f, tostring(txt), state))
        end
    end
end)

-- ---- envdc: the env entities' DataComponent values (0.1.6, Backend; code-research/review-research.md 13.4) -----------------
-- The world list's two shading environments are bare midday and writing them does nothing (13.2); the rendered look is the
-- midday base plus the resident env ENTITIES blended in (0x015E4293476BA62B, 0x6BCB56A58F70B487: exposure, global_lighting,
-- fog ...), and their values live in each entity's DataComponent instances (GUESS strong: Stingray's route).
--   envdc                      read only: walk World.entities, log each instance of EntityManager.data_component() that
--                              answers `exposure` (the string or the {key} form), with its exposure / global_lighting / sun keys
--   envdcset <key> <v> [v v]   set_property on each found instance that has the key; read back now, at the next tick and at 1 s
--   envdcrestore               every value envdcset changed back to what it read first (also on hub down)
--   envdcspawn [id hex]        option B (GUESS): spawn a copy of the env entity (#ID[...] form, default 015e4293476ba62b), its
--                              blend instance at a high priority and opacity 1; envdcset then writes its DataComponent too
local DC_KEYS = {'exposure', 'exposure_auto_enabled', 'baked_diffuse_tint', 'baked_diffuse_intensity', 'skydome_intensity',
    'sun_direction', 'sun_color', 'sun_intensity', 'directional_light_direction', 'directional_light_color'}
local DC_SCAN_MAX = 4000
local dc_found, dc_base, dc_form, dc_check, dc_spawned = {}, {}, nil, nil, {}

local function dcomp()
    local ok, c = pcall(function() return G('EntityManager').data_component() end)
    return ok and c or nil
end

local function dc_call(c, name, ...)
    local ok, a = pcall(function(...) return c[name](c, ...) end, ...)
    if ok then return true, a end
    local g = G('DataComponent')
    if g and g[name] then
        local ok2, a2 = pcall(g[name], c, ...)
        if ok2 then return true, a2 end
    end
    return false, a
end

local function dc_get(c, inst, key)
    local forms = dc_form == 'table' and {'table', 'string'} or {'string', 'table'}
    for _, form in ipairs(forms) do
        local ok, v = dc_call(c, 'get_property', inst, form == 'table' and {key} or key)
        if ok and v ~= nil then dc_form = dc_form or form return v end
    end
    return nil
end

local function dc_set(c, inst, key, value)
    return (dc_call(c, 'set_property', inst, dc_form == 'table' and {key} or key, value))
end

local function dc_insts(c, e)
    local ok, list = dc_call(c, 'instances', e)
    if not ok or list == nil then return {} end
    return type(list) == 'table' and list or {list}
end

local function dc_keys_text(c, inst)
    local parts = {}
    for _, k in ipairs(DC_KEYS) do
        local v = dc_get(c, inst, k)
        if v ~= nil then parts[#parts + 1] = k .. '=' .. show(v) end
    end
    return #parts > 0 and table.concat(parts, ', ') or 'no key answered'
end

local function dc_scan(tag)
    local c, w = dcomp(), world()
    if not c or not w then log('ENVDC ' .. tag .. ': FAIL (' .. (c and 'no main world' or 'EntityManager.data_component() unavailable') .. ')') return 0 end
    local ok, ents = pcall(function() return G('World').entities(w) end)
    if not ok or type(ents) ~= 'table' then log('ENVDC ' .. tag .. ': FAIL (World.entities unavailable: ' .. tostring(ents) .. ')') return 0 end
    dc_found = {}
    local seen, with_dc, walked = 0, 0, {}
    local ours_of = {}
    for _, d in ipairs(dc_spawned) do ours_of[d.e] = d.id end
    local function take(e, label)
        for i, inst in ipairs(dc_insts(c, e)) do
            if dc_get(c, inst, 'exposure') ~= nil then
                dc_found[#dc_found + 1] = {e = e, inst = inst, name = label}
                log(string.format('ENVDC %s: entity %s (%s), instance %d: %s', tag, tostring(e), label, i, dc_keys_text(c, inst)))
            end
        end
    end
    for _, e in ipairs(ents) do
        seen = seen + 1
        if seen > DC_SCAN_MAX then break end
        walked[e] = true
        if #dc_insts(c, e) > 0 then with_dc = with_dc + 1 end
        take(e, ours_of[e] and ('our copy ' .. ours_of[e]) or entity_name(e))
    end
    for _, d in ipairs(dc_spawned) do if not walked[d.e] then take(d.e, 'our copy ' .. d.id) end end -- not in the walk: added once
    log(string.format('ENVDC %s: %d entities walked (of %d), %d with DataComponent instances, %d instances answer exposure (key form %s) -> %s',
        tag, math.min(seen, DC_SCAN_MAX), #ents, with_dc, #dc_found, tostring(dc_form), #dc_found > 0 and 'OK (read only)' or 'FAIL (none answers)'))
    return #dc_found
end

local function dc_value(args)
    local a, b, c3 = num(args[1]), num(args[2]), num(args[3])
    if #args == 3 and a and b and c3 then local ok, v = pcall(function() return G('Vector3')(a, b, c3) end) return ok and v or nil end
    if #args == 1 and a then return a end
    return nil -- 0.1.6 (N6): one number or three, finite
end

local function dc_setkey(key, args)
    local v = dc_value(args)
    if v == nil then log('envdcset: give <key> <number> or <key> <x y z> (finite numbers; one or three) -> REFUSED') return end
    if #dc_found == 0 and dc_scan('envdcset') == 0 then return end
    local c = dcomp()
    if not c then log('ENVDCSET: FAIL (no DataComponent)') return end
    local n, writes = 0, {}
    for _, d in ipairs(dc_found) do
        local old = dc_get(c, d.inst, key)
        if old ~= nil then
            dc_base[d.inst] = dc_base[d.inst] or {}
            if dc_base[d.inst][key] == nil then dc_base[d.inst][key] = old end
            local ok = dc_set(c, d.inst, key, v)
            local now = dc_get(c, d.inst, key)
            n = n + 1
            writes[#writes + 1] = {inst = d.inst, name = d.name, want = v}
            log(string.format('ENVDCSET %s on %s: %s -> %s, set_property %s, read back %s -> %s', key, d.name, show(old), show(v),
                ok and 'answered' or 'FAILED', show(now), same(now, v) and 'OK (read again at the next tick and 1 s)' or 'FAIL'))
        end
    end
    if n == 0 then log('ENVDCSET ' .. key .. ': no found instance has this key -> FAIL') return end
    dc_check = {key = key, writes = writes, t = 0, step = 0}
end

local function dc_check_step(dt)
    local k = dc_check
    if not k then return end
    k.t = k.t + dt
    if k.step == 1 and k.t < 1 then return end
    local c = dcomp()
    for _, wr in ipairs(k.writes) do
        local now = c and dc_get(c, wr.inst, k.key)
        log(string.format('ENVDCSET %s on %s %s: %s -> %s', k.key, wr.name, k.step == 0 and 'at the next tick' or 'at 1 s', show(now),
            same(now, wr.want) and 'held (OK)' or 'CHANGED (the game rewrites it: try envdcspawn)'))
    end
    k.step = k.step + 1
    if k.step > 1 then dc_check = nil end
end

local function dc_restore(why)
    local c, n, ok_n = dcomp(), 0, 0
    if not c and next(dc_base) then -- 0.1.6 (the Tester B1): nothing answers: say so, keep the values for a retry
        local held = 0
        for _, keys in pairs(dc_base) do for _ in pairs(keys) do held = held + 1 end end
        log(string.format('ENVDC restore (%s): EntityManager.data_component() unavailable: %d changed values NOT put back (kept for envdcrestore) -> FAIL', why, held))
    end
    if c then
        for inst, keys in pairs(dc_base) do
            for key, old in pairs(keys) do
                dc_set(c, inst, key, old)
                n = n + 1
                if same(dc_get(c, inst, key), old) then ok_n = ok_n + 1 end
            end
        end
    end
    local gone, cb = 0, component()
    for _, d in ipairs(dc_spawned) do
        local okd = pcall(function() return G('EntityManager').destroy(d.e) end)
        local left = (cb and #instances_of(cb, d.e) or 0) + (c and #dc_insts(c, d.e) or 0)
        if okd and left == 0 then gone = gone + 1 end -- 0.1.6 (B1): destroyed = the call answered AND no instance left
    end
    if n > 0 or #dc_spawned > 0 then
        log(string.format('ENVDC restore (%s): %d of %d values back (read back), %d of %d copies destroyed (no instance left) -> %s', why, ok_n, n, gone,
            #dc_spawned, ok_n == n and gone == #dc_spawned and 'OK' or 'FAIL'))
    end
    if c then dc_base = {} end -- kept when nothing answered (a retry)
    dc_check, dc_spawned, dc_found = nil, {}, {}
end

local function dc_spawn(hex)
    local id = (hex or '015e4293476ba62b'):lower():gsub('^0x', '')
    local c, w = component()
    if not w then log('ENVDCSPAWN: FAIL (no main world)') return end
    local path = '#ID[' .. id .. ']'
    for _, d in ipairs(dc_spawned) do if d.id == id then log('ENVDCSPAWN ' .. path .. ': already spawned (one copy per id; envdcrestore first) -> REFUSED') return end end -- 0.1.6 (N7)
    if #dc_spawned >= 2 then log('ENVDCSPAWN: 2 copies held (envdcrestore first) -> REFUSED') return end
    local ok, e = pcall(function() return G('EntityManager').spawn(w, path, G('Vector3')(0, 0, 0)) end)
    if not ok or e == nil then log('ENVDCSPAWN ' .. path .. ': EntityManager.spawn FAIL (' .. tostring(e) .. '; the #ID form is a GUESS)') return end
    dc_spawned[#dc_spawned + 1] = {e = e, id = id}
    local insts = c and instances_of(c, e) or {}
    local held = 0
    for i, inst in ipairs(insts) do
        call(c, 'set_priority', inst, 1000)
        call(c, 'set_opacity', inst, 1)
        local _, pr = call(c, 'priority', inst)
        local _, op = call(c, 'opacity', inst)
        if same(pr, 1000) and same(op, 1) then held = held + 1 end -- 0.1.6 (D2): the verdict reads them back
        log(string.format('ENVDCSPAWN %s: entity %s, blend instance %d: priority %s, opacity %s (read back)', path, tostring(e), i, show(pr), show(op)))
    end
    local d = dcomp()
    local dn = d and #dc_insts(d, e) or 0
    log(string.format('ENVDCSPAWN %s: entity %s, %d blend instance(s), %d DataComponent instance(s) -> %s', path, tostring(e), #insts, dn,
        (#insts > 0 and held == #insts and dn > 0) and 'OK (envdcset writes it too; destroyed by envdcrestore / hub down)'
        or string.format('FAIL (%d of %d blend instances read back priority 1000 / opacity 1; kept until envdcrestore)', held, #insts)))
    dc_found = {}
end

-- ---- hubday: ONE hub daylight, ON by default (0.1.7, Backend; the lead; Riggs: "a proper daylight"; code-research/hub-daylight.md 5-6) ---------
-- The ship's two ACTIVE env entities (0x015E4293476BA62B: atmosphere / global_lighting / exposure / post; 0x6BCB56A58F70B487: fog / clouds /
-- shadows / lens / vignette) get the planet day base's values, written by key into their DataComponent instances (no env switch, no spawn).
-- Keys are u32 property ids (the same in the ship's entities and the day base): written in the first form the binding answers ('#ID[hex]'
-- the GUESS, then {'#ID[hex]'}, then the number). Each value read back; held at 1 Hz (the game writing it back is put right, counted);
-- `hublight night` / hub down: the saved originals back (read back); `hublight day` again; `hublight` the state.
-- HUBDAY BEGIN (generated by tools/gen_hubday.py from code-research/hub-daylight-values.tsv: do not edit by hand)
local HUBDAY = {
    {e = '015e4293476ba62b', c = 'atmosphere', k = '214b0356', t = 'b', s = 0, v = 1},
    {e = '015e4293476ba62b', c = 'atmosphere', k = '42951e83', t = 'v', s = {0, 0, 0}, v = {5.5, 13, 30}},
    {e = '015e4293476ba62b', c = 'atmosphere', k = '6d8e4cc2', t = 'f', s = 1, v = 3},
    {e = '015e4293476ba62b', c = 'atmosphere', k = '74d0d89a', t = 'v', s = {1, 1, 1}, v = {1, 1.2, 2}},
    {e = '015e4293476ba62b', c = 'atmosphere', k = '81836beb', t = 'b', s = 0, v = 1},
    {e = '015e4293476ba62b', c = 'atmosphere', k = '8c9866b1', t = 'f', s = 0.8, v = 0.75},
    {e = '015e4293476ba62b', c = 'atmosphere', k = 'af664c1e', t = 'f', s = 0, v = 10},
    {e = '6bcb56a58f70b487', c = 'cascaded_shadow_mapping', k = '6626ef4d', t = 'f', s = 0.5, v = 0.08},
    {e = '6bcb56a58f70b487', c = 'cascaded_shadow_mapping', k = '961fdbe2', t = 'f', s = 0.3, v = 0.03},
    {e = '6bcb56a58f70b487', c = 'cascaded_shadow_mapping', k = 'c26b3c46', t = 'f', s = 3000, v = 350},
    {e = '6bcb56a58f70b487', c = 'fog', k = '706f4bce', t = 'v', s = {1, 1, 1}, v = {0.45885, 0.41001, 0.32814}},
    {e = '6bcb56a58f70b487', c = 'fog', k = '71ba337f', t = 'v', s = {1, 1, 1}, v = {0.12792, 0.50417, 0.61696}},
    {e = '6bcb56a58f70b487', c = 'fog', k = '7225db59', t = 'f', s = 1, v = 0.5},
    {e = '6bcb56a58f70b487', c = 'fog', k = '81836beb', t = 'b', s = 0, v = 1},
    {e = '015e4293476ba62b', c = 'global_lighting', k = '7e596296', t = 'b', s = 0, v = 1},
    {e = '6bcb56a58f70b487', c = 'lens_flares_global', k = '33f1ae1c', t = 'v', s = {4, 4}, v = {16, 16}},
    {e = '6bcb56a58f70b487', c = 'lens_flares_global', k = '4714e36b', t = 'f', s = 0.3, v = 4},
    {e = '6bcb56a58f70b487', c = 'lens_flares_global', k = '633cda01', t = 'f', s = 2.5, v = 8},
    {e = '015e4293476ba62b', c = 'post_effects', k = '0235e826', t = 'f', s = 0.14, v = 0.2},
    {e = '015e4293476ba62b', c = 'post_effects', k = '45169103', t = 'f', s = 0.59, v = 0.3},
    {e = '015e4293476ba62b', c = 'post_effects', k = '78735609', t = 'f', s = 2.43, v = 2.6},
    {e = '015e4293476ba62b', c = 'post_effects', k = '7b1d7f18', t = 'f', s = 2.51, v = 2.7},
    {e = '6bcb56a58f70b487', c = 'render_utility', k = '2d7cb145', t = 'b', s = 0, v = 1},
    {e = '6bcb56a58f70b487', c = 'render_utility', k = 'c757983f', t = 'b', s = 0, v = 1},
    {e = '6bcb56a58f70b487', c = 'render_utility', k = 'e5d3c189', t = 'b', s = 0, v = 1},
    {e = '6bcb56a58f70b487', c = 'render_utility', k = 'eb0f461f', t = 'b', s = 0, v = 1},
    {e = '6bcb56a58f70b487', c = 'ssr', k = '5ae99570', t = 'f', s = 12, v = 8},
    {e = '6bcb56a58f70b487', c = 'vignette', k = '7bd2da5a', t = 'f', s = 0.85, v = 0.9},
    {e = '6bcb56a58f70b487', c = 'vignette', k = '80a44d41', t = 'f', s = 0.55, v = 0.5},
    {e = '6bcb56a58f70b487', c = 'volumetric_clouds', k = '87f2401c', t = 'b', s = 0, v = 1},
}
-- HUBDAY END
local HUBDAY_WAIT = 2   -- s after the hub is up: the ship's entities are there
local hubday = nil      -- this visit: {t, done, rows = {{inst, ent, key, form, old, want, name}}, ents = {hex = {e, inst, how}}, holds, rewrites}
local hubday_night = false -- `hublight night`: stays for the session until `hublight day`
local JOB_HUBDAY, JOB_ARRIVAL_SURVEY, JOB_EXPW = false, false, false -- 0.1.10 (0.2.153cl1): OFF by default; `hublight day` turns hubday on for the session

local function hd_key_forms(hex)
    return {{'#ID[' .. hex .. ']', 'string'}, {{'#ID[' .. hex .. ']'}, 'table'}, {tonumber(hex, 16), 'number'}}
end

local function hd_get(c, inst, hex, form)
    for _, f in ipairs(hd_key_forms(hex)) do
        if form == nil or form == f[2] then
            local ok, v = dc_call(c, 'get_property', inst, f[1])
            if ok and v ~= nil then return v, f[2] end
        end
    end
    return nil, nil
end

local function hd_set(c, inst, hex, form, value)
    for _, f in ipairs(hd_key_forms(hex)) do
        if f[2] == form then return (dc_call(c, 'set_property', inst, f[1], value)) end
    end
    return false
end

-- the day value in the type the game holds there (a boolean stays a boolean; a vector a Vector3 / Vector2)
local function hd_value(row, old)
    if row.t == 'b' then if type(old) == 'boolean' then return row.v ~= 0 end return row.v end
    if row.t == 'v' then
        local v = row.v
        if #v == 3 then local ok, x = pcall(function() return G('Vector3')(v[1], v[2], v[3]) end) return ok and x or nil end
        if #v == 2 and G('Vector2') then local ok, x = pcall(function() return G('Vector2')(v[1], v[2]) end) return ok and x or nil end
        return nil
    end
    return row.v
end

local function hd_same(a, b)
    if type(a) == 'boolean' or type(b) == 'boolean' then return a == b end
    return same(a, b)
end

-- 0.1.8 (Main's run 572cdb46: every entity's debug name is "", so no name matched; HUBDAY found 0): the entity's RESOURCE id, by the first
-- EntityManager function that answers (none is known: GUESSES, logged which), compared as hex
local HD_RES_FNS = {'resource_id', 'resource', 'resource_name', 'entity_resource', 'resource_type', 'entity_resource_name', 'type_name'}
local hd_res_fn = nil -- the one that answered, once found
local function hd_res(e)
    local em = G('EntityManager')
    if not em then return nil end
    local list = hd_res_fn and {hd_res_fn} or HD_RES_FNS
    for _, name in ipairs(list) do
        if em[name] then
            local ok, v = pcall(em[name], e)
            if ok and v ~= nil and tostring(v) ~= '' then hd_res_fn = name return tostring(v):lower() end
        end
    end
    return nil
end

-- the scan's picture (Main asked): the entity count; per entity with a DataComponent or a blend instance: its resource (if a reader
-- answers), its DataComponent instances and how many of the day keys each answers (in which form), its blend priority / opacity
local function hd_diag(c, ents)
    local cb = component()
    local lines, with_dc, with_sebc = 0, 0, 0
    for i, e in ipairs(ents) do
        if i > DC_SCAN_MAX then break end
        local dis = dc_insts(c, e)
        local sis = cb and instances_of(cb, e) or {}
        if #dis > 0 then with_dc = with_dc + 1 end
        if #sis > 0 then with_sebc = with_sebc + 1 end
        if (#dis > 0 or #sis > 0) and lines < 60 then
            lines = lines + 1
            local parts = {}
            for j, inst in ipairs(dis) do
                local n, form = 0, nil
                for _, r in ipairs(HUBDAY) do local v, f = hd_get(c, inst, r.k) if v ~= nil then n = n + 1 form = form or f end end
                local ex = dc_get(c, inst, 'exposure')
                parts[#parts + 1] = string.format('dc %d: %d of %d day keys answer%s%s', j, n, #HUBDAY, form and (' (form ' .. form .. ')') or '',
                    ex ~= nil and (', exposure=' .. show(ex)) or '')
            end
            for j, inst in ipairs(sis) do
                local _, pr = call(cb, 'priority', inst)
                local _, op = call(cb, 'opacity', inst)
                parts[#parts + 1] = string.format('sebc %d: priority %s, opacity %s', j, show(pr), show(op))
            end
            log(string.format('HUBDAY scan: entity %s, resource %s: %s', tostring(e), hd_res(e) or '? (no reader answered)', table.concat(parts, '; ')))
        end
    end
    log(string.format('HUBDAY scan: %d entities, %d with DataComponent instances, %d with blend instances; the resource reader: %s; EntityManager.data_component %s',
        #ents, with_dc, with_sebc, hd_res_fn or ('none answered (tried ' .. table.concat(HD_RES_FNS, ', ') .. ')'), c and 'answers' or 'MISSING'))
end

-- the ship's target entities: by name (the id in its debug name), by resource id (0.1.8), else by key fingerprint (the instance answering most of its keys)
-- ---- 0.1.11 (0.2.153cl1a, the lead): the exposure watch and the auto-exposure check, READ ONLY, one-shot -------------------
-- Riggs: the hub dims over time. Code Research: the ship has no auto_exposure component (VERIFIED), so the suspect would be an
-- entity of ours. 2 s after arrival ONE scan of the world's entities (up to DC_SCAN_MAX): any DataComponent instance answering
-- exposure_auto_enabled (0x55615813, or by name) is logged with its entity and resource as the suspect (no write); every
-- instance answering exposure (0xA802F64C) is then read every 10 s for 180 s and logged, then the watch stops by itself.
-- `expwatch` runs it again. Nothing is written.
local EXPW_KEY_AUTO, EXPW_KEY_EXP, EXPW_EVERY, EXPW_FOR = '55615813', 'a802f64c', 10, 180
local expw = nil -- this visit: {t, next, rows = {{e, inst, res}}, samples}
local function expw_scan(c)
    local ok, ents = pcall(function() return G('World').entities(world()) end)
    if not ok or type(ents) ~= 'table' then log('AUTOEXP: World.entities unavailable: no scan') return {} end
    local rows, with_dc, suspects = {}, 0, 0
    for i, e in ipairs(ents) do
        if i > DC_SCAN_MAX then break end
        local dis = dc_insts(c, e)
        if #dis > 0 then with_dc = with_dc + 1 end
        for j, inst in ipairs(dis) do
            local auto, form = hd_get(c, inst, EXPW_KEY_AUTO)
            if auto == nil then auto = dc_get(c, inst, 'exposure_auto_enabled') form = auto ~= nil and 'name' or nil end
            if auto ~= nil then
                suspects = suspects + 1
                log(string.format('AUTOEXP SUSPECT: entity %s (name "%s", resource %s) dc %d carries exposure_auto_enabled = %s (key form %s); '
                    .. 'exposure_target %s; no write', tostring(e), entity_name(e), hd_res(e) or '?', j, show(auto), tostring(form),
                    show((hd_get(c, inst, 'efc82d51')))))
            end
            local ex = hd_get(c, inst, EXPW_KEY_EXP)
            if ex == nil then ex = dc_get(c, inst, 'exposure') end
            if ex ~= nil and #rows < 8 then rows[#rows + 1] = {e = e, inst = inst, res = hd_res(e) or '?', j = j} end
        end
    end
    log(string.format('AUTOEXP: %d entities scanned, %d with DataComponent instances: %s', math.min(#ents, DC_SCAN_MAX), with_dc,
        suspects == 0 and 'none carries exposure_auto_enabled (0x55615813) -> no auto exposure in the world' or (suspects .. ' carry it (the SUSPECT lines above)')))
    return rows
end
local function expw_sample(c, tag)
    local parts = {}
    for _, r in ipairs(expw.rows) do
        local v = hd_get(c, r.inst, EXPW_KEY_EXP)
        if v == nil then v = dc_get(c, r.inst, 'exposure') end
        parts[#parts + 1] = string.format('%s/%d (res %s) %s', tostring(r.e), r.j, r.res, show(v))
    end
    expw.samples = expw.samples + 1
    log(string.format('EXPOSURE %s +%.0f s (read only, 0xA802F64C): %s', tag, expw.t, #parts > 0 and table.concat(parts, '; ') or 'no instance answers exposure'))
end
local function expw_step(dt)
    if not expw then return end
    expw.t = expw.t + dt
    if expw.t < expw.next then return end
    local c = dcomp()
    if not c then log('EXPOSURE watch: EntityManager.data_component() unavailable: stopped') expw = nil return end
    if not expw.rows then expw.rows = expw_scan(c) end
    expw_sample(c, expw.samples == 0 and 'watch start' or 'watch')
    expw.next = expw.next + EXPW_EVERY
    if expw.t >= 2 + EXPW_FOR then log(string.format('EXPOSURE watch done: %d samples over %d s; stopped (`expwatch` again)', expw.samples, EXPW_FOR)) expw = nil end
end

local function hd_find(c)
    local w = world()
    local ok, ents = pcall(function() return G('World').entities(w) end)
    if not ok or type(ents) ~= 'table' then return nil, 'World.entities unavailable' end
    local want, keys_of = {}, {}
    for _, r in ipairs(HUBDAY) do want[r.e] = true keys_of[r.e] = keys_of[r.e] or {} keys_of[r.e][#keys_of[r.e] + 1] = r.k end
    local found = {}
    for i, e in ipairs(ents) do
        if i > DC_SCAN_MAX then break end
        local name = entity_name(e):lower()
        local res = hd_res(e) -- 0.1.8
        for hex in pairs(want) do
            local by_name, by_res = name:find(hex, 1, true), res and res:find(hex, 1, true)
            if not found[hex] and (by_name or by_res) then
                local insts = dc_insts(c, e)
                if #insts > 0 then found[hex] = {e = e, inst = insts[1], how = by_name and ('by name ' .. name) or ('by resource ' .. res .. ' (EntityManager.' .. tostring(hd_res_fn) .. ')')} end
            end
        end
    end
    for hex in pairs(want) do
        if not found[hex] then -- the fingerprint: answering min(3, its keys) of its keys and most of them; an entity taken by another target is skipped
            local best, best_n, taken = nil, 0, {}
            for _, f in pairs(found) do taken[f.e] = true end
            for i, e in ipairs(ents) do
                if i > DC_SCAN_MAX then break end
                for _, inst in ipairs(taken[e] and {} or dc_insts(c, e)) do
                    local n = 0
                    for _, k in ipairs(keys_of[hex]) do if hd_get(c, inst, k) ~= nil then n = n + 1 end end
                    if n > best_n then best, best_n = {e = e, inst = inst}, n end
                end
            end
            if best and best_n >= math.min(3, #keys_of[hex]) and best_n * 2 >= #keys_of[hex] then
                best.how = string.format('by its keys (%d of %d answer; %s)', best_n, #keys_of[hex], entity_name(best.e))
                found[hex] = best
            end
        end
    end
    return found, nil, ents
end

local function hubday_on(why)
    local c = dcomp()
    if not c then log('HUBDAY (' .. why .. '): FAIL (EntityManager.data_component() unavailable): no daylight') return end
    local found, err, ents = hd_find(c)
    if not found then log('HUBDAY (' .. why .. '): FAIL (' .. err .. ')') return 0 end
    if not next(found) then
        if not hubday.diag_said or hubday.last_try then hubday.diag_said = true pcall(hd_diag, c, ents) end -- 0.1.8: what the scan sees
        if not hubday.last_try then log(string.format('HUBDAY (%s): no ship env entity found yet: again in 2 s (up to 30 s)', why)) return 0 end
        -- 0.1.8 (the lead): the best effort: the first DataComponent instance answering exposure takes ALL the day values (said so)
        for i, e in ipairs(ents) do
            if i > DC_SCAN_MAX then break end
            for _, inst in ipairs(dc_insts(c, e)) do
                if dc_get(c, inst, 'exposure') ~= nil then
                    local how = 'BEST EFFORT: the first instance answering exposure (' .. tostring(e) .. '), not identified as this entity'
                    found['015e4293476ba62b'] = {e = e, inst = inst, how = how}
                    found['6bcb56a58f70b487'] = {e = e, inst = inst, how = how}
                    break
                end
            end
            if next(found) then break end
        end
        if not next(found) then log(string.format('HUBDAY (%s): after 30 s no ship env entity and no instance answering exposure -> DAY FAIL (see the HUBDAY scan lines)', why)) return 0 end
    end
    hubday.rows, hubday.ents = {}, found
    local n, ok_n, missing = 0, 0, 0
    for hex, f in pairs(found) do log(string.format('HUBDAY (%s): ship entity %s -> %s', why, hex, f.how)) end
    for _, r in ipairs(HUBDAY) do
        local f = found[r.e]
        if not f then missing = missing + 1
        else
            local old, form = hd_get(c, f.inst, r.k)
            if old == nil then
                log(string.format('HUBDAY %s %s on %s: the key answers in no form (string / table / number) -> FAIL', r.c, r.k, r.e))
            else
                local want = hd_value(r, old)
                if want == nil then log(string.format('HUBDAY %s %s: its day value has no type here (%d floats) -> SKIPPED', r.c, r.k, #r.v))
                else
                    local wrote = hd_set(c, f.inst, r.k, form, want)
                    local now = hd_get(c, f.inst, r.k, form)
                    local ok = hd_same(now, want)
                    n = n + 1
                    if ok then ok_n = ok_n + 1 end
                    hubday.rows[#hubday.rows + 1] = {inst = f.inst, ent = r.e, key = r.k, form = form, old = old, want = want, name = r.c}
                    log(string.format('HUBDAY %s %s (key form %s): %s -> %s, set_property %s, read back %s -> %s', r.c, r.k, form, show(old), show(want),
                        wrote and 'answered' or 'FAILED', show(now), ok and 'OK' or 'FAIL'))
                end
            end
        end
    end
    local nents = 0
    for _ in pairs(found) do nents = nents + 1 end
    log(string.format('HUBDAY (%s): %d of %d day values written and read back on %d ship entit%s%s -> %s', why, ok_n, n, nents, nents == 1 and 'y' or 'ies',
        missing > 0 and string.format(' (%d values: their entity not found)', missing) or '', n > 0 and ok_n == n and missing == 0 and 'DAY ON' or 'DAY FAIL'))
    return n
end

local function hubday_hold()
    local c = dcomp()
    if not c or not hubday.rows then return end
    for _, row in ipairs(hubday.rows) do
        local now = hd_get(c, row.inst, row.key, row.form)
        if not hd_same(now, row.want) then
            hd_set(c, row.inst, row.key, row.form, row.want)
            hubday.rewrites = (hubday.rewrites or 0) + 1
            if hubday.rewrites <= 5 or hubday.rewrites % 100 == 0 then
                log(string.format('HUBDAY hold %s %s: the game changed it to %s: written back (%d rewrites)', row.name, row.key, show(now), hubday.rewrites))
            end
        end
    end
end

local function hubday_restore(why)
    if not hubday or not hubday.rows or #hubday.rows == 0 then hubday = nil return end
    local c = dcomp()
    if not c then
        log(string.format('HUBDAY restore (%s): EntityManager.data_component() unavailable: %d values NOT put back -> FAIL', why, #hubday.rows))
        hubday = nil
        return
    end
    local ok_n = 0
    for i = #hubday.rows, 1, -1 do -- 0.1.9 (the Tester B1): in reverse, so the first saved original of a key written twice wins
        local row = hubday.rows[i]
        hd_set(c, row.inst, row.key, row.form, row.old)
    end
    local first = {} -- the read-back against each (instance, key)'s FIRST saved original
    for _, row in ipairs(hubday.rows) do
        local id = tostring(row.inst) .. '/' .. row.key
        if first[id] == nil then first[id] = row.old end
        if hd_same(hd_get(c, row.inst, row.key, row.form), first[id]) then ok_n = ok_n + 1 end
    end
    log(string.format('HUBDAY restore (%s): %d of %d ship values back (read back) -> %s', why, ok_n, #hubday.rows, ok_n == #hubday.rows and 'OK' or 'FAIL'))
    hubday = nil
end

local function hubday_step(dt)
    if hubday_night or not hubday then return end
    hubday.t = hubday.t + dt
    if not hubday.done then
        if hubday.t < HUBDAY_WAIT then return end
        hubday.try_t = (hubday.try_t or 2) + dt
        if hubday.try_t < 2 then return end -- 0.1.8: a try every 2 s, up to 30 s (late spawns)
        hubday.try_t = 0
        hubday.last_try = hubday.t >= HUBDAY_WAIT + 30
        local ok, n = pcall(hubday_on, 'the hub is up')
        if not ok then log('HUBDAY: FAILED (' .. tostring(n) .. ')') hubday.done = true return end
        if (n or 0) > 0 or hubday.last_try then hubday.done = true hubday.hold_t = 0 end
        return
    end
    hubday.hold_t = (hubday.hold_t or 0) + dt
    if hubday.hold_t >= 1 then
        hubday.hold_t = 0
        local ok, err = pcall(hubday_hold)
        if not ok then log('HUBDAY hold: FAILED (' .. tostring(err) .. ')') end
    end
end

local function hublight_cmd(arg)
    local a = arg and arg:lower()
    if a == 'night' then
        hubday_night, JOB_HUBDAY = true, false
        if hubday then hubday_restore('hublight night') end
        log('HUBLIGHT night: the ship\'s own values (stays until hublight day)')
    elseif a == 'day' then
        hubday_night, JOB_HUBDAY = false, true
        if hubday and hubday.rows and #hubday.rows > 0 then log('HUBLIGHT day: already day') return end
        hubday = {t = HUBDAY_WAIT}
        hubday_step(0)
    else
        log(string.format('HUBLIGHT: %s; %d day values in the table; %s (hublight day | night)', hubday_night and 'night' or 'day',
            #HUBDAY, hubday and hubday.rows and string.format('%d written, %d rewrites', #hubday.rows, hubday.rewrites or 0) or 'nothing written this visit'))
    end
end

-- 0.1.10 (0.2.153cl1; Riggs: "after a while, everything dims out ... things run behind the screen"; the lead): the experimental
-- background jobs OFF by default: the hub daylight (`hublight day` turns it on) and the arrival's ENV / prop survey (`probe` asks)
local function jobs_line()
    log(string.format('JOBS (companion 0.3.0): wind: ON (0.5 s steps, its package once); the command file: %s; exposure watch + auto-exposure check: %s (read only, 180 s one-shot; `expwatch`); hubday: %s (2 s tries up to 30 s, then a 0.5 s hold; '
        .. '`hublight day`); arrival ENV / prop survey: %s (once; `probe`); envset / gloom / fire_storm / midday: idle (only after a command); '
        .. 'envdc / envdcset / DC_KEYS: idle (only after a command); lights: idle (only after a command); restores at hub down: ON (only what a command wrote)',
        dev_commands_on() and 'read (dev commands on)' or 'not read (dev commands off)', expw and 'ON' or 'off', (JOB_HUBDAY or hubday) and 'ON' or 'off', JOB_ARRIVAL_SURVEY and 'ON' or 'off'))
end

-- ---- commands ------------------------------------------------------------------------------------------------------
local USAGE = 'envset <name|path> [..] [opacity] | envclear | wind dx dy speed [gust] | wind off | ambient x | exposure ev '
    .. '| envdc | envdcset <key> <v> [v v] | envdcrestore | envdcspawn [id] | hublight [day | night] | jobs | expwatch '
    .. '| sky x | sun [elev azim [r g b [x]]] '
    .. '| restore | lights [r] | '
    .. 'lighton [intensity] [range] | lightrestore | probe'

local function run(line)
    local words = {}
    for w in line:gmatch('%S+') do words[#words + 1] = w end
    local cmd = words[1] and words[1]:lower()
    if not cmd then return end
    local args = {unpack(words, 2)}
    local x, y = num(args[1]), num(args[2]) -- 0.1.6 (B2): finite numbers only
    if cmd == 'cwind' then return end -- dev-section's C wind command (Backend w7p), not ours: left alone, no log
    if cmd == 'wind' then
        if wind_auto then wind_auto.done = true end -- a command takes over from the default for this visit
        if args[1] and args[1]:lower() == 'off' then
            if wind then wind_off('asked') else log('WIND: nothing is on') end
        else
            local dx, dy, sp, gu = num(args[1]), num(args[2]), num(args[3]), args[4] and num(args[4])
            if not (dx and dy and sp) or (args[4] and not gu) or sp < 0 or sp > 50 or (gu and (gu < 0 or gu > 1)) or dx * dx + dy * dy < 1e-12 then
                log('wind: give dx dy speed [gust] (finite; speed 0..50, gust 0..1, a non-zero direction; e.g. wind 0.8 0.6 5), or wind off -> REFUSED') return end
            wind_on(dx, dy, sp, gu or 0.6)
        end
    elseif cmd == 'envset' then
        if args[1] then env_set(table.remove(args, 1), args) else log('envset: give a name or path (' .. USAGE .. ')') end
    elseif cmd == 'envclear' then if env then env_clear('asked') else log('ENVCLEAR: nothing is set') end
    elseif cmd == 'ambient' or cmd == 'exposure' or cmd == 'sky' then
        if not x then log(cmd .. ': give a number') return end
        if next(base) == nil then env_probe('baseline') end
        if cmd == 'ambient' then
            apply('AMBIENT x' .. args[1], writes_for(ambient_key, function(v) return scaled(v, x) end))
        elseif cmd == 'exposure' then
            apply('EXPOSURE ' .. args[1] .. ' ev', writes_for(function(b)
                return auto_exposure_on(b) and 'exposure_target' or 'exposure' end, function(v) return scaled(v, 2 ^ x) end))
        else
            apply('SKY x' .. args[1], writes_for(function() return 'skydome_intensity' end, function(v) return scaled(v, x) end))
        end
    elseif cmd == 'sun' then
        if next(base) == nil then env_probe('baseline') end
        local c = component()
        if not c then log('SUN: FAIL (no blend component)') return end
        if not x then sun_read(c) return end
        if not y then log('sun: give <elevation> <azimuth> [r g b [x]]') return end
        local r, gg, b, k = num(args[3]), num(args[4]), num(args[5]), num(args[6])
        local rgb = r and gg and b and {r, gg, b} or nil
        sun_set(string.format('SUN elevation %s, azimuth %s%s', args[1], args[2], rgb and string.format(', colour (%s %s %s)',
            args[3], args[4], args[5]) or ''), x, y, rgb, k or 1)
    elseif cmd == 'restore' then
        if next(touched) then restore('asked') else log('restore: nothing was changed') end
    elseif cmd == 'lights' then scan(x or DEFAULT_RADIUS)
    elseif cmd == 'lighton' then light_on(x or DEFAULT_INTENSITY, y or DEFAULT_RANGE)
    elseif cmd == 'lightrestore' then light_restore('asked')
    elseif cmd == 'probe' then env_probe('asked')
    elseif cmd == 'envdc' then dc_scan('asked')
    elseif cmd == 'envdcset' then if args[1] then dc_setkey(table.remove(args, 1), args) else log('envdcset: give <key> <v> [v v]') end
    elseif cmd == 'envdcrestore' then if next(dc_base) or #dc_spawned > 0 then dc_restore('asked') else log('envdcrestore: nothing was changed') end
    elseif cmd == 'envdcspawn' then dc_spawn(args[1])
    elseif cmd == 'hublight' then hublight_cmd(args[1]) -- 0.1.7
    elseif cmd == 'jobs' then jobs_line() -- 0.1.10
    elseif cmd == 'expwatch' then expw = {t = 2, next = 2, samples = 0} expw_step(0) -- 0.1.11
    else log('unknown command "' .. line .. '" (' .. USAGE .. ')') end
end

-- ---- the tick: twice a second -------------------------------------------------------------------------------------
local started, on_ship, gate = false, false, nil
hd2.every(0.5, function()
    if not started then
        if not module_loaded('dev_section.dll') then return end -- quiet: nothing at all without dev-section
        started = true
        hf_open()
        local okf, sandbox = pcall(function() return getfenv(1) ~= _G end)
        log(string.format('on: dev_section.dll is loaded; commands from %s; HellForge bridge %s; env %s, Application %s, '
            .. 's3d %s', tostring(command_path()), hf_lib and 'on (mod-lua.dev-section-lua.log, load_package)' or
            'not available', okf and (sandbox and 'a sandbox' or '_G') or 'unknown', G('Application') and 'found' or 'MISSING',
            rawget(_G, 's3d') ~= nil and 'found' or 'absent'))
    end
    -- the gate: ds_hub_active() when the DLL has it, else the ship state; a 1 -> 0 or the DLL gone restores everything
    local gs = hd2.game_state()
    local hub = hub_active()
    local ship = gs ~= nil and gs.state == SHIP
    if hub == 'no export' then
        if gate ~= 'ship' then gate = 'ship' log('gate: dev_section.dll has no ds_hub_active export; the ship state decides') end
    elseif hub ~= 'gone' then
        if gate ~= 'hub' then gate = 'hub' log('gate: ds_hub_active() from dev_section.dll') end
        ship = ship and hub == 1
    else ship = false end
    if ship and not on_ship then
        if JOB_ARRIVAL_SURVEY then env_probe('ship arrival') end -- 0.1.10: off by default (`probe` asks)
        wind_auto = {t = 0} -- the default wind starts once its package is resident
        if JOB_HUBDAY and not hubday_night then hubday = {t = 0} end -- 0.1.7: the hub daylight; 0.1.10: OFF by default (`hublight day`)
        if JOB_EXPW then expw = {t = 0, next = 2, samples = 0} end -- 0.1.11: the read-only exposure watch; 0.3.0: off (`expwatch` with the dev commands on)
        jobs_line()
    end
    if not ship and on_ship then
        local why = hub == 'gone' and 'dev_section.dll gone' or gate == 'hub' and hub == 0 and 'hub down: ds_hub_active 0'
            or 'left the ship'
        log('gate closed (' .. why .. '): clearing the sky, restoring the environment and the lights')
        wind_auto = nil
        expw = nil -- 0.1.11
        for _, step in ipairs({{'wind_off', wind_off}, {'env_clear', env_clear}, {'restore', restore}, {'light_restore', light_restore}, {'dc_restore', dc_restore}, {'hubday_restore', hubday_restore}}) do
            local ok, err = pcall(step[2], why) -- 0.1.6 (the Tester N4): one failing step must not skip the rest
            if not ok then log('gate closed: ' .. step[1] .. ' FAILED (' .. tostring(err) .. '); the other restores still run') end
        end
        found = {}
        -- the baseline is per ship visit (Tester B1): the next arrival records a fresh one
        base, ship_insts, ours, key_form = {}, {}, {}, nil
    end
    on_ship = ship
    if ship then wind_auto_step(0.5) end
    if ship then dc_check_step(0.5) end -- 0.1.6: envdcset's read-backs
    if ship then hubday_step(0.5) end -- 0.1.7: the hub daylight
    if ship then expw_step(0.5) end -- 0.1.11: the exposure watch (read only)
    if ship and env then
        if env.state == 'loading' then load_step(env)
        elseif env.se then apply_se(env.se) end
    end
    local text = dev_commands_on() and read_commands() or nil -- 0.3.0: inert unless the cfg turns the dev commands on
    if text and text ~= '' then
        for line in text:gmatch('[^\r\n]+') do
            if ship then run(line) else log('command "' .. line .. '" ignored: not on the ship'
                .. (gs and gs.state == SHIP and ' (the hub is not up)' or '')) end
        end
    end
end)

return true
