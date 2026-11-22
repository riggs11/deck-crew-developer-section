# Developer Section: modder notes (0.3.0)

## Layout

| path | what |
|---|---|
| `mod/dev-section/src/` | the C source. `main.c` is the entry point; the `ds_*.c/.h` files are the systems. HellForge compiles it into `dev_section.dll` against its C SDK. |
| `mod/dev-section/hellforge-data.json` | the data spec: our units, materials and textures, plus game resources referenced by id. HellForge builds it from each player's own game. |
| `mod/dev-section/models`, `textures`, `maps`, `animations` | our own files that the spec uses. The licensed kit files aren't here (see `KIT-FILES.txt`). |
| `mod/dev-section/dev_section.cfg` | settings, read at game start |
| `tests/` | offline tests (C and Python); they need no game |
| `tools/` | `dev.py` / `lua.py` (the dev command channel) and the generators for our shipped files |

## Conventions

- **Every OK line reads the game state back.** A system logs OK only after reading back what it changed.
- **Background jobs are off unless a feature needs them.** The `JOBS` line at hub build lists each one with its state and
  period. Experimental probes stay behind cfg keys, or behind dev commands.
- **Logs:** the release log gate (`ds_loggate.h`) keeps one summary line per system. `log_verbose = 1` restores the
  detailed lines.
- **Hooks:** before you add a hook, check every caller for volatile registers that are reused across the hooked call.
- **Game content enters by id only.** Never commit extracted game files, game pixels or memory dumps.

## Dev commands

Set `dev_commands = 1` and the `HELLFORGE_DIR` environment variable, then run, for example:

```
python tools/dev.py "where"
```

The mod polls the command file only while `dev_commands = 1`.

## Licence

Forks and derived work must credit Riggs and the Deck Crew Modding Team and link
https://github.com/riggs11/deck-crew-developer-section (see LICENSE).
