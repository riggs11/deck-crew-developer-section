# Developer Section: player guide (0.3.0)

Developer Section turns the Super Destroyer into a test room, with a hub around it. You can try weapons, stratagems and
vehicles without the usual limits:
- you take no damage and the mission timer stands still;
- there are no enemies, and stratagems have no cooldown or use limit;
- support weapons and backpacks lie ready on racks and on the floor;
- the hub has firing ranges with targets, walk-on pads that open the Armory, Loadout and war table, a teleporter with a
  map, ambient crew, wind and a day sky.

## Settings

Edit `mods/dev-section/dev_section.cfg` and restart the game. Each setting has a comment above it. `1` means on and `0`
means off. The ones most players change:

| setting | what it does |
|---|---|
| `god_mode` | no damage |
| `freeze_timer` | the mission timer stands still |
| `enemies_off` | no enemies |
| `strat_free` | no stratagem cooldowns or use limits |
| `floor_items` / `max_items` | support weapons and backpacks on the floor, and how many |
| `rack2_items` | primaries, secondaries and grenades on a second rack (0 = off) |
| `menu_pads` | the walk-on pads that open the game's menus |

Leave `dev_commands = 0` unless you're developing the mod. It turns on the command channel that `tools/dev.py` uses.

## If something goes wrong

HellForge writes the mod's log to `HellForge/logs/sessions/<session>/mod-riggs.dev-section.log`.
- When the hub is built, the log prints one `JOBS` line, listing every system and whether it's on.
- `log_verbose = 1` in the cfg turns on the detailed log.
When you report a problem, attach that log.
