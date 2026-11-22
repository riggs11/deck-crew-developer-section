-- dev-section's proving chunk (Coder, 2026-11-22; MERGE.md route B): read only, nothing in the game is written.
-- Run by ds_lua.c from the game's lua_pcall on the script thread: DsLuaTick(dt, hub, x, y, z), DsLuaLog(text).
-- It logs the globals it can reach, one shading-environment record, the hub transitions and the tick rate.

-- the engine API: a raw global, else under s3d or stingray (run A, w7l: not raw globals; the companion pack found them
-- under s3d), else through _G's own metatable (pcall: the game's errors on unknown names). Returns the value and where
local function lookup(name)
    local v = rawget(_G, name)
    if v ~= nil then return v, '_G' end
    for _, holder in ipairs({'s3d', 'stingray'}) do
        local t = rawget(_G, holder)
        if type(t) == 'table' then
            v = rawget(t, name)
            if v ~= nil then return v, holder end
        end
    end
    local ok, mv = pcall(function() return _G[name] end)
    if ok and mv ~= nil then return mv, 'the _G metatable' end
    return nil, nil
end
local function G(name) return (lookup(name)) end
local function found(name)
    local v, where = lookup(name)
    return v ~= nil and ('found (' .. where .. ')') or 'MISSING'
end
local function log(text) DsLuaLog(text) end

local started, last_hub, ticks, window, window_ticks = false, nil, 0, 0, 0

local function probe()
    local ok_w, w = pcall(function() return G('Application').main_world() end)
    if not ok_w or not w then log('probe: no main world') return end
    local ok_e, ents = pcall(function() return G('World').entities(w) end)
    local n_ent = ok_e and type(ents) == 'table' and #ents or -1
    local ok_c, c = pcall(function() return G('EntityManager').shading_environment_blend_component(w) end)
    local n_inst = 0
    if ok_c and c and n_ent > 0 then
        for _, e in ipairs(ents) do
            local ok_i, list = pcall(function() return c:instances(e) end)
            if ok_i and type(list) == 'table' then n_inst = n_inst + #list
            elseif ok_i and list ~= nil then n_inst = n_inst + 1 end
        end
    end
    local ok_u, units = pcall(function() return G('World').units(w) end)
    log(string.format('probe (read only): %d entities, %d shading-environment instances, %s units, blend component %s',
        n_ent, n_inst, ok_u and type(units) == 'table' and tostring(#units) or 'no', ok_c and c and 'found' or 'MISSING'))
end

DsLuaTick = function(dt, hub, x, y, z)
    if not started then
        started = true
        local ffi_ok = pcall(require, 'ffi')
        -- the lead: is _G strict (a metatable whose __index errors), and what do the raw reads give
        local mt = getmetatable(_G)
        local idx = mt and rawget(mt, '__index')
        log(string.format('_G metatable %s (__index %s, __newindex %s); rawget(_G, EntityManager) %s, rawget(_G, s3d) %s, '
            .. 'rawget(_G, stingray) %s', mt and 'set' or 'none', type(idx), mt and type(rawget(mt, '__newindex')) or 'nil',
            type(rawget(_G, 'EntityManager')), type(rawget(_G, 's3d')), type(rawget(_G, 'stingray'))))
        log(string.format('on via lua_pcall: EntityManager %s, World %s, Unit %s, Light %s, Vector3 %s, ShadingEnvironment %s, '
            .. 'Application %s; ffi %s, io %s, os %s; env %s, s3d %s', found('EntityManager'), found('World'), found('Unit'),
            found('Light'), found('Vector3'), found('ShadingEnvironment'), found('Application'), ffi_ok and 'ok' or 'MISSING',
            found('io'), found('os'), getfenv(1) == _G and '_G' or 'a sandbox', G('s3d') ~= nil and 'found' or 'absent'))
    end
    if hub ~= last_hub then
        if hub == 1 then
            log(string.format('hub up: player at (%.1f %.1f %.1f)', x, y, z))
            probe()
        else
            log('hub down: the close call (the restore point) runs on the script thread')
        end
        last_hub = hub
    end
    if hub == 1 then
        ticks, window, window_ticks = ticks + 1, window + dt, window_ticks + 1
        if window >= 10 then
            log(string.format('%d ticks in %.1f s (%.1f a second), %d in all', window_ticks, window, window_ticks / window, ticks))
            window, window_ticks = 0, 0
        end
    end
end
