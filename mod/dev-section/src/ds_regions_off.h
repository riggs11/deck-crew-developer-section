/* ds_regions_off.h (0.3.0rl1b, the public release; the R&D lead): the build WITHOUT the generated region tables (ds_regions.h,
 * ds_regionmesh.h, ds_swamp_dress.h, ds_sw_floor.h: Riggs dropped the regions in rg0, and ds_swamp_dress.h holds game-derived
 * placements, so none of them is in the public source). main.c includes this instead when DS_REGIONS is 0 (the default):
 * the same types, every table empty, so the region code (off since sk1 / rg0) compiles and does nothing. The one real table
 * left is kDsSwFloorRemove: the 11 pieces of our own octagon floor (floor2k, layout.json) that rg0's read-back checks are held.
 * No data from the game here. */
#ifndef DS_REGIONS_OFF_H
#define DS_REGIONS_OFF_H
#include <stdint.h>

/* ds_regions.h's types (the runtime regions build: empty) */
typedef struct DsRgnStamp { uint64_t unit; float x, y, half; int sector; const char* name; int box0, boxes; uint64_t copy, copy_tex, copy_htex; } DsRgnStamp;
typedef struct DsRgnSector { const char* compass; const char* name; int first, n; float probe[5][3]; float console[2]; const char* looks; } DsRgnSector;
typedef struct DsRgnPackage { uint64_t id; float mb; int sector; const char* name; } DsRgnPackage;
typedef struct DsRgnBox { int stamp; float cx, cy, cz, hl, ht, hh, yaw, pitch; } DsRgnBox;
static const uint64_t kDsRgnDesc[6] = {0};
#define DS_RGN_PACKAGES 0
static const DsRgnPackage kDsRgnPackages[1] = {{0}};
#define DS_RGN_STAMPS 0
static const DsRgnStamp kDsRgnStamps[1] = {{0}};
#define DS_RGN_BOXES 0
static const DsRgnBox kDsRgnBoxes[1] = {{0}};
#define DS_RGN_SECTORS 8 /* the 8 octagon wedges (their arrays keep their size; no sector has data) */
static const DsRgnSector kDsRgnSectors[DS_RGN_SECTORS] = {{"N", "-"}, {"NE", "-"}, {"E", "-"}, {"SE", "-"}, {"S", "-"}, {"SW", "-"}, {"W", "-"}, {"NW", "-"}};

/* ds_regionmesh.h's types (the region meshes: none) */
typedef struct DsRmDep { uint64_t type, hash; } DsRmDep;
typedef struct DsRmMesh { int sector; uint64_t unit; float x, y, z, yaw; int dep0, ndeps; float probe[5][3]; int box0, nbox; const char* name; float tol; } DsRmMesh;
typedef struct DsRmBox { int mesh; float cx, cy, cz, hl, ht, hh, yaw, pitch; } DsRmBox;
#define DS_RM_MESHES 0
static const DsRmMesh kDsRmMeshes[1] = {{0}};
static const DsRmDep kDsRmDeps[1] = {{0}};
#define DS_RM_PACKAGES 0
static const DsRgnPackage kDsRmPackages[1] = {{0}};
#define DS_RM_BOXES 0
static const DsRmBox kDsRmBoxes[1] = {{0}};

/* ds_swamp_dress.h's types (the swamp dressing: none) */
typedef struct DsSdKind { uint64_t unit; int tier; } DsSdKind;
typedef struct DsSdRow { uint16_t kind; float x, y, z; float r[9]; } DsSdRow;
#define DS_SD_KINDS 0
static const DsSdKind kDsSdKinds[1] = {{0}};
#define DS_SD_ROWS 0
#define DS_SD_TILTED 0
static const DsSdRow kDsSdRows[1] = {{0}};
static const uint64_t kDsSdPkgA[1] = {0};
static const uint64_t kDsSdPkgB[1] = {0};
static const float kDsSwRing[4][2] = {{0}};

/* ds_sw_floor.h's types (the SE floor replacement: none; the octagon pieces it would take, for rg0's read-back) */
#define DS_SW_FLOOR_REMOVE 11
static const short kDsSwFloorRemove[DS_SW_FLOOR_REMOVE] = {61, 62, 63, 68, 71, 98, 99, 100, 101, 102, 103}; /* our octagon floor's SE pieces */
typedef struct DsSwBox { float cx, cy, cz, hl, ht, hh, yaw, pitch; } DsSwBox;
#define DS_SW_FLOOR_TILES 0
static const DsSwBox kDsSwFloorTiles[1] = {{0}};
#define DS_SW_QUADS_CUT 0
static const short kDsSwQuadsCut[DS_SW_QUADS_CUT + 1] = {-1};
typedef struct DsSwRem { short quad, corner; float x, y; uint64_t unit; const char* name; } DsSwRem;
#define DS_SW_REMS 0
static const DsSwRem kDsSwRems[1] = {{0}};
static const float kDsSwInner[4][2] = {{0}};
#endif
