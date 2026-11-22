# Developer Section

**By Riggs and the Deck Crew Modding Team** · https://github.com/riggs11/deck-crew-developer-section

Developer Section is a Helldivers 2 mod for HellForge. It adds a dev room on the Super
Destroyer and a hub to test weapons and stratagems freely:
- no damage and a frozen mission timer;
- no enemies and free stratagems;
- the support weapons and backpacks on racks;
- firing ranges, vehicles and a day sky.

Version 0.3.0 is the first open-source release.

## Install (players)

1. Install HellForge and run the game through it once.
2. Download the 0.3.0 release zip from this repository's Releases page.
3. Unzip it into your HellForge `mods` folder, so you get `mods/dev-section/hellforge-mod.json`.
4. Start the game through HellForge. It builds the mod and its game resources from your own copy of the game.

Settings live in `mods/dev-section/dev_section.cfg`. Every line is commented. The dev command channel
(`dev_commands`) is off by default.

## Building from source (modders)

`mod/dev-section/` is a HellForge source mod: C code in `src/`, the data spec `hellforge-data.json`, and our own
models, textures, maps and animations.
1. Copy (or link) `mod/dev-section` into your HellForge `mods` folder as `dev-section`.
2. Start HellForge. It compiles `src/` into `dev_section.dll` and builds the data spec from your game copy.
   - You need the HellForge SDK headers, which come with HellForge (the C SDK, `sdk 18` in `hellforge-mod.json`).
   - `package-mod --mod <installation>/mods/dev-section` makes a shareable zip.

**Licensed kit files are not in this repository.** Some hub props use assets from KitBash3D (Military Outpost) and
GT Grid (Armada). They ship only inside the release zip, under Riggs' licences. `mod/dev-section/KIT-FILES.txt` lists
them. A build from this repository alone is missing those props unless you copy the `models/kit` and `textures/kit`
folders from the release zip. You may not extract or reuse those files for anything else.

`tools/dev.py` and `tools/lua.py` send dev commands to a running game, once you set `dev_commands = 1` in the cfg. Set
the `HELLFORGE_DIR` environment variable to your HellForge folder first.

## Licence

The Developer Section License 1.0 (see [LICENSE](LICENSE) and [NOTICE](NOTICE)) lets you use, change, fork and build on
this mod, including releasing your own versions. Every copy, fork or derived work you publish must:
1. credit **Riggs** as the original author;
2. credit the **Deck Crew Modding Team**;
3. link to **https://github.com/riggs11/deck-crew-developer-section**.

The credit and link go in your README and on every public page where the work is offered or shown. Modified versions
must be marked as modified.

## Third-party content

- Helldivers 2 game content belongs to Arrowhead Game Studios and isn't included here. HellForge rebuilds it from each
  player's own game.
- The KitBash3D and GT Grid assets in the release zip aren't covered by the Developer Section License (see CREDITS.md).
- Helldivers 2 is a trademark of Arrowhead Game Studios and Sony Interactive Entertainment. This fan-made mod isn't
  affiliated with or endorsed by them.

See [CREDITS.md](CREDITS.md) for everyone who helped.
