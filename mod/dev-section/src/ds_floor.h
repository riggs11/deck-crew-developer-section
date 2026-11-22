/* floor_items (0.1.0): which support weapons and backpacks lie on the floor, where, and their log lines.
 * No HellForge calls here (offline tests link this file); main.c loads the packages and spawns the pickups. */
#ifndef DS_FLOOR_H
#define DS_FLOOR_H

#include <stddef.h>
#include <stdint.h>

#define DS_FLOOR_MAX 59         /* 36 support weapons + 23 backpacks (= DS_MAX_ITEMS_LIMIT) */
#define DS_FLOOR_ROW 12         /* items per row */
#define DS_FLOOR_START 6.0f     /* m ahead of the landing spot to the first row */
#define DS_FLOOR_STEP 2.0f      /* m between items in a row and between rows of one group */
#define DS_FLOOR_GAP 4.0f       /* m from the last support row to the first backpack row */
#define DS_FLOOR_RACK_SUPPORT 12
#define DS_FLOOR_RACK_BACKPACK 4

struct DsMenuEntry; /* ds_menu_lists.h (Frontend, generated) */

typedef enum DsFloorKind { DS_FLOOR_SUPPORT, DS_FLOOR_BACKPACK } DsFloorKind;

typedef struct DsFloorItem
{
    uint64_t entity;    /* HF_ENTITY_ resource the floor spawn takes (ds_menu_lists.h `entity`, never 0) */
    uint32_t id;        /* HF_ITEM_ loadout id (for logs; GL-28 and its backpack share one) */
    DsFloorKind kind;
    const char* name;   /* the list's name */
    const char* wanted; /* the rack name this one replaces (missing from the list), or NULL */
} DsFloorItem;

typedef struct DsFloorSpot
{
    float right, ahead; /* local m: right of / ahead of the landing spot along its facing */
    float gx, gy;       /* position in the 2D ground frame main.c passes (DsFloorPlace) */
} DsFloorSpot;

typedef enum DsFloorPkg { DS_PKG_RESIDENT, DS_PKG_LOADED, DS_PKG_REFUSED } DsFloorPkg;

/* The Writer's first rack (build order v0.1.0), in order. */
extern const char* const kDsFloorRackSupport[DS_FLOOR_RACK_SUPPORT];
extern const char* const kDsFloorRackBackpack[DS_FLOOR_RACK_BACKPACK];

/* Picks from list[n] (DsMenuEntry rows; only the SUPPORT and BACKPACK groups count):
 * the wanted support names, the wanted backpacks, then the rest of SUPPORT, then the rest of BACKPACK, each in list
 * order, no item twice, only rows with an entity (a row with entity 0 counts as missing); stops at max (clamped to 0 .. DS_FLOOR_MAX). Names match exactly, else ignoring case and
 * everything but letters and digits. A name not in the list takes the first item of its group, in list order, that
 * is neither picked nor wanted, and sets .wanted. Returns the count written to out. */
int DsFloorPickFrom(const struct DsMenuEntry* list, size_t n, const char* const* support, size_t ns,
                    const char* const* backpack, size_t nb, int max, DsFloorItem* out);
/* The same over Frontend's generated weapon list and the first rack. */
int DsFloorPick(int max, DsFloorItem* out);

/* Local spots for items[n] (n <= DS_FLOOR_MAX): support rows first, then backpack rows; rows of DS_FLOOR_ROW centred
 * on the facing line (right = 0); the first row DS_FLOOR_START ahead. Sets right/ahead only. */
void DsFloorLayout(const DsFloorItem* items, int n, DsFloorSpot* spots);
/* Ground-frame position of each spot for a landing spot (ox, oy) facing yaw radians. The ground frame is 2D
 * (gx, gy); main.c maps it to the game's axes (Stingray is z-up: likely world x/y, unverified).
 * yaw 0 faces +gy; positive yaw turns forward from +gy toward +gx (yaw +pi/2 faces +gx), i.e. clockwise seen
 * from above when +gx is to the right of +gy. forward = (sin yaw, cos yaw), right = (cos yaw, -sin yaw).
 * If the game's yaw turns the other way, pass -yaw (a mirror would only swap the order inside a row);
 * or pass the facing vector to DsFloorPlaceDir. */
void DsFloorPlace(DsFloorSpot* spots, int n, float ox, float oy, float yaw);
/* The same with the facing as a ground vector (fx, fy), normalised here; right = (fy, -fx). (0, 0) -> forward +gy. */
void DsFloorPlaceDir(DsFloorSpot* spots, int n, float ox, float oy, float fx, float fy);

/* "ITEM <name> pkg=<resident|loaded|refused> -> entity N" when placed, else "... -> skipped (<why>)". */
void DsFloorItemLine(const DsFloorItem* it, DsFloorPkg pkg, int placed, uint32_t entity, const char* why, char* out,
                     size_t size);
/* "ITEM swap: <wanted> not in the list -> <name>" (empty string when the item is not a swap). */
void DsFloorSwapLine(const DsFloorItem* it, char* out, size_t size);
/* "ITEMS placed X/N". */
void DsFloorSummaryLine(int placed, int total, char* out, size_t size);

/* ship_wield (0.1.2): every armory weapon row of ds_menu_lists.h (all groups), for the main.c pass. */
size_t DsWeaponCount(void);
/* Row i: its entity resource (0: none) and catalogue name; 0 for i out of range. */
int DsWeaponAt(size_t i, uint64_t* entity, const char** name);

#endif
