# Developer Section: generators of our own files (public tree, tools/generators/)

These scripts rebuild the Developer Section's OWN shipped models and textures. The folders mirror the project layout
so each script finds its inputs by its own relative paths: run each from its own folder (`python <script>`; Python 3.11+,
numpy, Pillow; the [B] scripts in Blender 4.5: `blender -b --python <script> -- ...`).

## Environment
- `DS_FONT_DIR`: a folder holding STENCIL.TTF, bahnschrift.ttf, arialbd.ttf (not bundled: not ours). The texture
  scripts with lettering stop with a message when it is unset.
- `DS_CREDITS` (optional): the path of CREDITS.md, for make_murals.py's names cross-check (skipped when unset).

## Order (some read another's output)
1. mod/proposals/designer/kitbash/convert/signs/make_signs.py  (signs PNGs + signs_cells.json; read by 2, 5, 6)
2. mod/proposals/designer/hub/: make_hub_textures.py, make_hub_wall_textures.py, make_hub_shell.py,
   make_hub_walls_glb.py (layout.json "hub_walls" from ../octagon/make_hub_walls.py)
3. mod/proposals/designer/roads/make_road_junction.py, make_road_textures.py, make_road_junction_textures.py; then
   mod/proposals/compiler/roads/make_roads.py
4. floor / walls / lobby: compiler/floor2k/make_floor2k_units.py (--uv 25 25 --cells 5 for the shipped ground_250),
   compiler/octagon/make_ground_corner.py, designer/floor2k/make_floor2k_ground.py, designer/wall/make_wall_panel.py,
   make_wall_textures.py, designer/lobby-deck/make_lobby_deck.py, make_lobby_textures.py
5. kitbash/convert/tools/: make_sign_maps.py, make_wear_atlas.py, make_paint_sets.py, make_pmodel_textures.py
6. the sky: compiler/hub-redress/make_sky.py (writes models/sky + textures/sky in the current folder)
7. the thank-you corner: designer/hub/thankyou/make_murals.py; then [B] designer/kitbash/tools/make_thankyou.py and
   make_flag_chain.py (`--preview <dir>` renders previews only)
8. animation/cloth/make_cloth_anims.py windsock flag_turkey (reads the two glbs in designer/kitbash/pmodels/)

Checked from this folder (2026-11-22): make_sky.py, make_hub_textures.py, make_hub_shell.py (after make_signs.py),
make_road_junction.py + make_roads.py reproduce the shipped files byte for byte; make_murals.py pixel for pixel.

## Shipped files with NO generator here
- Kit-derived (KB3D Military Outpost / GT Grid Armada; licensed, shipped in the mod package, never in this repo):
  models/kit/hub_* except hub_wind_probe_windsock and hub_radar_spin's own parts, textures/kit/kit_kb_*, kit_gt_*,
  kit_corrugated_*, kit_hut_*, kit_gear_*, kit_hesco_strip_*, kit_sandbag_course_*, kit_camonet_*.
- models/kit/hub_wind_probe_windsock.glb: our own geometry, but its generator (make_pmodels.py) builds every P-model's
  preview materials from kit textures, so it stays private.
- textures/ds_section_base_1024x1280.png, ds_section_pads_v2_1024x1280.png, ds_section_mra_flat_64.png,
  ds_section_normal_flat_64.png (made with a one-off script); textures/kit/kit_signs2_mra_64 / _normal_64,
  kit_signs3_mra_64 / _normal_64 (flat maps), kit_signs3_albedo_1024x512 (signs3 with the alpha dropped),
  kit_signs2_albedo_1024 (a copy of signs2_albedo_1024); models/floor_section.glb (its old generator no longer
  reproduces it).
- designer/hub/thankyou/flag_turkey_albedo.png: redrawn by hand to the official flag geometry (an input here).
