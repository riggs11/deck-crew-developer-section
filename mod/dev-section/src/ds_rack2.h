/* rack 2 (Frontend proposal for 0.2.22): primaries, secondaries and grenades as floor pickups in the dev room, behind the
 * Helldiver (the first rack, support weapons and backpacks, lies ahead). Which items, where, and the package budget.
 * No HellForge calls here (offline tests link this file); main.c loads, spawns and switches the pickup zones on, on
 * the floor items' own path. */
#ifndef DS_RACK2_H
#define DS_RACK2_H

#include <stddef.h>
#include <stdint.h>
#include "ds_floor.h"
#include "ds_rack2_pkg.h"

#define DS_RACK2_MAX 24          /* rack2_items at most: 2 rows of 12 per group would need more packages than exist */
#define DS_RACK2_BUDGET_MAX 32   /* rack2_pkg_budget at most (HellForge holds 64 for every mod together) */
#define DS_RACK2_FIRST 12
#define DS_RACK2_ROW DS_FLOOR_ROW   /* items per row */
/* m BEHIND the Helldiver to the first row (16.5 from 2026-11-14 until 0.2.136). In the ship room the items are placed
 * world-aligned facing +y from the platform centre, and the lobby (the lobby deck, ds_lobby_zone.h) spans x -21.919..0,
 * y -17.933..0 there (pads: mod/proposals/lead/menu-pads/src/ds_pads.c). 19.0 (Main, 2026-11-15) puts the first row
 * behind the lobby's -y edge (-17.933), about 1 m clear. The last row (4 at most) is at y -25.0; the platform's -y edge
 * is at -63.76. */
#define DS_RACK2_START 19.0f
#define DS_RACK2_STEP DS_FLOOR_STEP /* m between items and between rows */

/* The first rack 2: 4 primaries, 4 secondaries, 4 grenades, one of each group in turn (names as ds_menu_lists.h). */
extern const char* const kDsRack2First[DS_RACK2_FIRST];

/* Picks up to max (clamped to 0 .. DS_RACK2_MAX) items from rows[n] (kDsRack2Pkg's shape): first kDsRack2First in
 * order, then the rest one group at a time in turn (primary, secondary, grenade), each in table order. Only rows with
 * an entity and a package; no entity twice. A first-rack name not in the table is skipped (swaps[] counts it, its
 * name in *missing when not NULL). out[i].kind is DS_FLOOR_SUPPORT (unused here); group[i] gets the row's group. */
int DsRack2PickFrom(const DsRack2PkgRow* rows, size_t n, int max, DsFloorItem* out, uint8_t* group, int* missing);
int DsRack2Pick(int max, DsFloorItem* out, uint8_t* group, int* missing);

/* The row in kDsRack2Pkg of an entity, or NULL. */
const DsRack2PkgRow* DsRack2Row(uint64_t entity);

/* Local spots behind the Helldiver: one block per group (primary, secondary, grenade), rows of DS_RACK2_ROW centred on
 * the facing line, the first row DS_RACK2_START behind (ahead < 0), each further row and each next group's first row
 * DS_RACK2_STEP further back. Sets right/ahead only (DsFloorPlaceDir does the rest). */
void DsRack2Layout(const uint8_t* group, int n, DsFloorSpot* spots);

/* May rack 2 ask HellForge for this package? already = this mod asked for it before (no new hold); used = new packages
 * rack 2 has asked for so far. 1 yes, 0 over budget. */
int DsRack2MayAsk(int already, int used, int budget);

/* "RACK2 placed X/N (P primary, S secondary, G grenade): new packages U/B, over budget K". */
void DsRack2SummaryLine(int placed, int total, const int per_group[3], int used, int budget, int over, char* out,
                        size_t size);

#endif
