"""Makes chunk/companion.lua: the companion (src/addon.lua, the one source) for ds_lua. HD2Runtime's require is swapped
for a shim on ds_lua's DsLuaTick(dt, hub, x, y, z) / DsLuaLog(text):
  hd2.mod():log  -> DsLuaLog (the C side adds the "DSLUA " prefix, so the body's own is taken off)
  hd2.every      -> timers summed from DsLuaTick's dt; all of them run at once on the close call (hub = 0), so the
                    body sees the hub down and restores on the script thread
  hd2.after      -> one-shot timers on the same clock
  hd2.game_state -> {state = 3} while hub = 1, {state = 0} on the close call
  hd2.local_player -> the position ds_lua passes
Usage: python make_companion.py <addon.lua> <companion.lua>"""
import sys

REQUIRE = "local hd2 = require('mods/skyeshade/hd2runtime')\n"

SHIM = r'''-- ds_lua shim (tools/make_companion.py): HD2Runtime's calls on DsLuaTick / DsLuaLog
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
'''


def main(src, dst):
    text = open(src, encoding='utf-8').read().replace('\r\n', '\n')
    if text.count(REQUIRE) != 1:
        raise SystemExit('the HD2Runtime require line is not there exactly once: ' + src)
    out = text.replace(REQUIRE, SHIM)
    with open(dst, 'w', encoding='utf-8', newline='\n') as f:
        f.write('-- made by tools/make_companion.py from src/addon.lua: do not edit\n' + out)
    print('%s: %d bytes' % (dst, len(out)))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
