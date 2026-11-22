/* 0.2.149 hub build 1 (Backend): the hub shell's units, the teleporter's destinations and return pads, the menu layout,
 * and the enemy probes' pure lookups. No HellForge calls here (tests/test_ds_hub.c links it).
 * Sources: the Compiler's compiler/hub-areas (hashes), the Designer's designer/hub/hub_units.json / return_pads.json
 * (platform coordinates: m from the platform centre, +x east, +y north), Code Research's hub1-enemy-probes.md. */
#ifndef DS_HUB_H
#define DS_HUB_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DS_HUB_MARK_UP 0.015f     /* a unit's origin above its surface (the Compiler / the Designer's table) */
#define DS_HUB_PLAT_HX 59.778f    /* the platform's half-size: PLAT_NX 6 x PLAT_DX 19.926 / 2 */
#define DS_HUB_PLAT_HY 63.76f     /* PLAT_NY 8 x PLAT_DY 15.94 / 2 */
#define DS_HUB_TP_HALF 2.0f       /* the teleporter pad: 4 x 4 m */
#define DS_HUB_RET_HALF 1.5f      /* a return pad: 3 x 3 m */
#define DS_HUB_ARRIVE_OUT 3.0f    /* the arrival: this far past a destination's return pad, away from the platform centre */
#define DS_HUB_TP_X 12.0f         /* the teleporter (hub_units.json) */
#define DS_HUB_TP_Y -8.0f
#define DS_HUB_BACK_X 18.0f       /* a return pad's target: 2 m east of the teleporter pad, clear of its board (x 9..15) */
#define DS_HUB_BACK_Y -8.0f

/* the 13 area / console units (yaw 0, origin = the rect centre) */
typedef struct DsHubUnit { const char* name; uint64_t res; float x, y, hx, hy; } DsHubUnit;
static const DsHubUnit kDsHubUnits[] = {
    {"gun_range", 0xFCFAA10AA58A8964ull, 0, 177, 50, 105},
    {"field_range", 0x4F0E7B2239FDAACAull, 176, 0, 106, 80},
    {"enemy_lineup", 0xDA03E9CEDD4A913Eull, -176, -15, 106, 97},
    {"friendly_lineup", 0x3B7A471866EAEDADull, 145, 133.5f, 85, 41.5f},
    {"poi_spawn", 0x26C26AC28A37B103ull, 120, -140, 40, 40},
    {"poi_lineup", 0x6C895CC8BA50A252ull, -70, -160, 130, 40},
    {"poi_lineup_south", 0x5C9CC92EEA7929C3ull, 0, -245, 120, 37},
    {"particle_room", 0xA572FD1A3EA16ED0ull, -105, 135, 35, 35},
    {"audio_room", 0x7FD403C70A435663ull, -235, 111, 35, 19},
    {"lookout_tower", 0xEE665A528EB9460Eull, -170, 135, 15, 15},
    {"race_start", 0x00BFF2A83CC07CF6ull, 185, -190, 15, 15},
    {"teleporter", 0x86E9B428D73DB09Cull, 12, -8, 3.15f, 4.4f},
};
#define DS_HUB_UNITS_N ((int)(sizeof kDsHubUnits / sizeof kDsHubUnits[0]))
#define DS_HUB_RETURN_PAD 0x55E9FA5766A5EF6Full /* riggs/dev_section/hub/return_pad, one unit per destination */

/* 0.2.151: rows written by v151_apply.py from ds_hub_walls.h (the moved pads, the gate-based arrivals).
 * the teleporter's destinations, in return_pads.json's order (the Designer, 13:36: every pad outside its area rect with a
 * 0.5 m margin), then the lobby (no pad); `from` says whose the pad spot is */
/* biome: a biome site (the lead: nothing is built there yet; the menu says so); fixed: (ax, ay) is the arrival (return_pads.json's
 * `arrival`), else DsHubArrival computes it */
typedef struct DsHubDest { const char* name; float px, py; int pad; const char* from; int biome, fixed; float ax, ay, yaw; } DsHubDest; /* yaw: the pad's turn, degrees (return_pads.json yaw_deg: its text reads for the player walking up) */
static const DsHubDest kDsHubDests[] = {
    {"GUN RANGE", 0.0f, 70.0f, 1, "return_pads.json + main entrance", 0, 1, 0.0f, 73.8f, 180.0f},
    {"FIELD RANGE", 68.0f, 0.0f, 1, "return_pads.json + main entrance", 0, 1, 71.8f, 0.0f, 90.0f},
    {"ENEMY LINE-UP", -67.806f, 71.471f, 1, "return_pads.json + main entrance", 0, 1, -71.8f, 71.471f, -136.507f},
    {"FRIENDLY LINE-UP", 64.1f, 89.908f, 1, "return_pads.json + main entrance", 0, 1, 64.1f, 93.8f, 144.926f},
    {"POI SPAWN", 112.821f, -97.778f, 1, "return_pads.json + main entrance", 0, 1, 112.821f, -101.8f, 49.086f},
    {"POI LINE-UP", -66.559f, -117.904f, 1, "return_pads.json + main entrance", 0, 1, -66.559f, -121.8f, -29.445f},
    {"PARTICLE ROOM", -98.606f, 97.667f, 1, "return_pads.json + main entrance", 0, 1, -98.606f, 101.8f, -134.726f},
    {"AUDIO ROOM", -197.666f, 96.5f, 1, "return_pads.json + main entrance", 0, 1, -201.8f, 96.5f, -115.201f},
    {"LOOKOUT TOWER", -166.714f, 115.719f, 1, "return_pads.json + main entrance", 0, 1, -166.714f, 121.8f, -124.765f},
    {"POI LINE-UP SOUTH", 90.0f, -202.0f, 1, "return_pads.json", 0, 1, 90.0f, -210.0f, 0.0f},
    {"THANK-YOU CORNER", 92.0f, 190.0f, 1, "return_pads.json", 0, 1, 92.0f, 193.0f, -180.0f},
    {"RACE START", 185.0f, -179.0f, 1, "return_pads.json", 0, 1, 185.0f, -182.0f, -0.0f},
    {"N ICY GLACIER", 0.0f, 362.0f, 1, "return_pads.json", 1, 0, 0.0f, 0.0f, 180.0f},
    {"NE TUNDRA", 255.973f, 255.973f, 1, "return_pads.json", 1, 0, 0.0f, 0.0f, 135.0f},
    {"E FOREST", 362.0f, 0.0f, 1, "return_pads.json", 1, 0, 0.0f, 0.0f, 90.0f},
    {"SE SWAMP", 255.973f, -255.973f, 1, "return_pads.json", 1, 0, 0.0f, 0.0f, 45.0f},
    {"S VOLCANIC JUNGLE", 0.0f, -362.0f, 1, "return_pads.json", 1, 0, 0.0f, 0.0f, 0.0f},
    {"SW MAGMA DESERT", -255.973f, -255.973f, 1, "return_pads.json", 1, 0, 0.0f, 0.0f, -45.0f},
    {"W DESERT DUNES", -362.0f, 0.0f, 1, "return_pads.json", 1, 0, 0.0f, 0.0f, -90.0f},
    {"NW CITY", -255.973f, 255.973f, 1, "return_pads.json", 1, 0, 0.0f, 0.0f, -135.0f},
    {"LOBBY", 0, 0, 0, "the room's target", 0, 0, 0, 0, 0},
};
#define DS_HUB_DESTS_N ((int)(sizeof kDsHubDests / sizeof kDsHubDests[0]))

/* where a destination puts the Helldiver: its pad + DS_HUB_ARRIVE_OUT along the pad's direction from the platform centre */
static inline void DsHubArrival(const DsHubDest* d, float* x, float* y)
{
    float r = hypotf(d->px, d->py);
    if (d->fixed) { *x = d->ax; *y = d->ay; return; }
    if (!d->pad || r < 1.0f) { *x = d->px; *y = d->py; return; }
    *x = d->px + d->px / r * DS_HUB_ARRIVE_OUT;
    *y = d->py + d->py / r * DS_HUB_ARRIVE_OUT;
}

/* 1 when the point (platform coordinates) is on the platform (its sections), else on the 2 km ground */
static inline int DsHubOnPlatform(float x, float y) { return fabsf(x) <= DS_HUB_PLAT_HX && fabsf(y) <= DS_HUB_PLAT_HY; }

/* a unit's world z for a walk surface z: on the platform surface + 0.015 (the lobby deck's rule); on the ground (its top
 * DS_F2K_GROUND_DOWN = 0.03 under the surface, when there is one) ground + 0.015 */
static inline float DsHubZ(float x, float y, float surface, int ground)
{
    return DsHubOnPlatform(x, y) || !ground ? surface + DS_HUB_MARK_UP : surface - 0.03f + DS_HUB_MARK_UP;
}

/* 1 when (x, y) is inside the square pad centred (cx, cy) of half side h */
static inline int DsHubInside(float x, float y, float cx, float cy, float h) { return fabsf(x - cx) <= h && fabsf(y - cy) <= h; }
/* the same for a pad turned by yaw degrees (the point taken into the pad's own frame) */
static inline int DsHubInsideYaw(float x, float y, float cx, float cy, float h, float yaw_deg)
{
    float a = yaw_deg * 3.14159265f / 180.0f, c = cosf(a), s = sinf(a), dx = x - cx, dy = y - cy;
    return fabsf(c * dx + s * dy) <= h && fabsf(-s * dx + c * dy) <= h;
}

/* ---- the teleporter menu (screen units, 1080 high, `width` wide): 3 columns of 7 + CLOSE */
#define DS_HUB_COLS 3
#define DS_HUB_BTN_W 380.0f
#define DS_HUB_BTN_H 64.0f
#define DS_HUB_GAP 14.0f
typedef struct DsHubBox { float x0, y0, x1, y1; } DsHubBox;
typedef struct DsHubLayout { DsHubBox panel, header, button[DS_HUB_DESTS_N], close, map; float title_x, title_y; } DsHubLayout; /* map: 0.2.150 */
static inline void DsHubLayoutFor(float width, DsHubLayout* l)
{
    int rows = (DS_HUB_DESTS_N + DS_HUB_COLS - 1) / DS_HUB_COLS;
    float gw = DS_HUB_COLS * DS_HUB_BTN_W + (DS_HUB_COLS - 1) * DS_HUB_GAP, gh = rows * DS_HUB_BTN_H + (rows - 1) * DS_HUB_GAP;
    float pw = gw + 80, ph = gh + 80 + 70 + DS_HUB_BTN_H + 40, x0 = (width - pw) * 0.5f, y0 = (1080 - ph) * 0.5f;
    l->panel = (DsHubBox){x0, y0, x0 + pw, y0 + ph};
    l->header = (DsHubBox){x0, y0, x0 + pw, y0 + 70};
    l->title_x = x0 + 30;
    l->title_y = y0 + 35;
    for (int i = 0; i < DS_HUB_DESTS_N; i++)
    {
        int c = i % DS_HUB_COLS, r = i / DS_HUB_COLS;
        float bx = x0 + 40 + c * (DS_HUB_BTN_W + DS_HUB_GAP), by = y0 + 70 + 40 + r * (DS_HUB_BTN_H + DS_HUB_GAP);
        l->button[i] = (DsHubBox){bx, by, bx + DS_HUB_BTN_W, by + DS_HUB_BTN_H};
    }
    float cy = y0 + 70 + 40 + gh + 30;
    l->close = (DsHubBox){x0 + pw - 40 - 240, cy, x0 + pw - 40, cy + DS_HUB_BTN_H};
    l->map = (DsHubBox){x0 + 40, cy, x0 + 40 + 240, cy + DS_HUB_BTN_H}; /* 0.2.150: the MAP view */
}
/* the pick under (x, y): 0..DESTS_N-1 a destination, DS_HUB_DESTS_N CLOSE, DS_HUB_DESTS_N + 1 MAP (0.2.150), -1 none */
static inline int DsHubHit(const DsHubLayout* l, float x, float y)
{
    for (int i = 0; i < DS_HUB_DESTS_N; i++)
        if (x >= l->button[i].x0 && x <= l->button[i].x1 && y >= l->button[i].y0 && y <= l->button[i].y1) return i;
    if (x >= l->close.x0 && x <= l->close.x1 && y >= l->close.y0 && y <= l->close.y1) return DS_HUB_DESTS_N;
    if (x >= l->map.x0 && x <= l->map.x1 && y >= l->map.y0 && y <= l->map.y1) return DS_HUB_DESTS_N + 1;
    return -1;
}

/* ---- the probes' pure lookups (Code Research, hub1-enemy-probes.md); reads go through a callback, never a write */
typedef int (*DsHubReadFn)(void* ctx, uint64_t at, void* out, size_t n); /* 0 read */
#define DS_HUB_ETYPE_OFF 0xF12EA0u /* EntityManager + this: the entity-type rows (VERIFIED 0x58138B) */
#define DS_HUB_ETYPE_ROWS 4096u
/* P1: the row of an entity resource, linear from res & 0xFFF; 1 found (*row, *comps, *count, *sid), 0 not (an empty key 0,
 * GUESS, or 4096 probes: *probes), -1 unreadable */
static inline int DsHubEtype(DsHubReadFn rd, void* ctx, uint64_t rows, uint64_t res, uint32_t* row, uint64_t* comps, uint64_t* count, uint32_t* sid,
    uint32_t* probes)
{
    *probes = 0;
    if (!rows || !res) return -1;
    for (uint32_t i = 0; i < DS_HUB_ETYPE_ROWS; i++)
    {
        uint32_t r = (uint32_t)((res + i) & 0xFFFu);
        uint8_t b[32];
        if (rd(ctx, rows + (uint64_t)r * 32, b, sizeof b)) return -1;
        *probes = i + 1;
        uint64_t key;
        memcpy(&key, b, 8);
        if (key == res) { *row = r; memcpy(comps, b + 8, 8); memcpy(count, b + 16, 8); memcpy(sid, b + 24, 4); return 1; }
        if (!key) return 0;
    }
    return 0;
}

#define DS_HUB_NATIVE_OFF 0xF12478u /* EntityManager + this + table * 8: native table pointers */
#define DS_HUB_AI_TABLE 302         /* AiEnemyComponentData */
#define DS_HUB_AI_HASH 0x9D0EEFB5u
#define DS_HUB_AI_SIZE 732u
#define DS_HUB_AI_SLOTS 316u        /* CONFIRMED by Stingtail for this build */
#define DS_HUB_AI_MIN 0xC8u
#define DS_HUB_AI_TOTAL 120712u     /* 0.2.150 (Code Research): t-12 holds the table's total, 316 * 16 + 158 * 732 */
#define DS_HUB_AI_RECORDS 0x13C0u   /* the records start at t + 316 * 16 */
/* 0.2.150: the header's six u32 at t-24..t-4: t-16 the type hash, t-12 the total (0.2.149's 732 / 316 read was wrong:
 * the slots are compiled into the lookup) */
static inline int DsHubAiHeaderOk(const uint32_t h[6]) { return h[2] == DS_HUB_AI_HASH && h[3] == DS_HUB_AI_TOTAL; }
/* P5: the header's six u32 at t-24..t-4 -> the slot count (the one == 316, checked with "LDLD", the hash and the size);
 * 0 refused */
static inline uint32_t DsHubAiSlots(const uint32_t h[6])
{
    if (h[0] != 0x444C444Cu || h[2] != DS_HUB_AI_HASH || h[3] != DS_HUB_AI_SIZE) return 0; /* "LDLD" little-endian */
    for (int k = 1; k < 6; k++)
        if (h[k] == DS_HUB_AI_SLOTS) return h[k];
    return 0;
}
/* P5: the record index of res: entries {u64 key, u32 record, u32 0} from key % slots, +1 wrap; 1 found, 0 not, -1 unreadable */
static inline int DsHubAiFind(DsHubReadFn rd, void* ctx, uint64_t t, uint32_t slots, uint64_t res, uint32_t* rec)
{
    if (!t || !slots || !res) return -1;
    for (uint32_t i = 0; i < slots; i++)
    {
        uint32_t s = (uint32_t)((res % slots + i) % slots);
        uint8_t b[16];
        if (rd(ctx, t + (uint64_t)s * 16, b, sizeof b)) return -1;
        uint64_t key;
        memcpy(&key, b, 8);
        if (key == res) { memcpy(rec, b + 8, 4); return *rec < slots ? 1 : 0; }
        if (!key) return 0;
    }
    return 0;
}
/* the vanilla check before a first write: a melee bug's band 2 / 3 / 2.5 */
static inline int DsHubAiVanilla(const float v[3]) { return fabsf(v[0] - 2.0f) < 1e-3f && fabsf(v[1] - 3.0f) < 1e-3f && fabsf(v[2] - 2.5f) < 1e-3f; }

/* P2's default package order (GUESS, ship-enemies 1c): base_faction, bugs, effects_bugs, env_bugs */
static const uint64_t kDsHubPkgOrder[] = {0xF6FB08CC02D24255ull, 0x89DE9C3D26D2ADC1ull, 0x7BB9ECF8AC258C77ull, 0x6FA8FB795E82246Dull};
#define DS_HUB_PKG_MAX 12
/* 0.2.150 (Code Research, hub1-enemy-probes.md 2e; VERIFIED from the Compiler's members.pkl unless marked): each type's own
 * packages (its unit, bones, state machine, animations), then the texture packages bugs / effects_bugs. The tutorial
 * mission 3b2c86dd5b316eb2 is left out on purpose (the lead: a fallback only, to give by hand). unit: what the type's record
 * should give (logged against the live read; GUESS for Scavenger / Hunter). One table: Code Research may change it. */
#define DS_HUB_TEX_PKGS 2
static const uint64_t kDsHubTexPkgs[DS_HUB_TEX_PKGS] = {0x89DE9C3D26D2ADC1ull /* bugs */, 0x7BB9ECF8AC258C77ull /* effects_bugs */};
typedef struct DsHubPkgType { const char* name; uint64_t res, unit; int unit_guess, n; uint64_t pkg[2]; } DsHubPkgType;
static const DsHubPkgType kDsHubPkgTypes[] = {
    {"Warrior", 0xBE39E313A1E46BB9ull, 0xBE39E313A1E46BB9ull, 0, 1, {0x94D5C96412FDBBDBull, 0}},
    {"Bile Spitter", 0x72A83E49CED6DB3Dull, 0x72A83E49CED6DB3Dull, 0, 1, {0x93E4BD568CCD515Dull, 0}},
    {"Hive Guard", 0xA1F37BF2A40FBDE4ull, 0xA1F37BF2A40FBDE4ull, 0, 1, {0x90AEEFEB7184560Cull, 0}},
    {"Charger", 0x1A7FCDFF98C664B0ull, 0x1A7FCDFF98C664B0ull, 0, 1, {0xEA2B289BB6C14CFEull, 0}},
    {"Scavenger", 0x51EEA86BF6997E4Eull, 0xC14E0E887E7D2106ull, 1, 2, {0x4738D3010ED84415ull, 0xE341318C4CDADCF0ull}},
    {"Hunter", 0x3D0E03E2D574E1CAull, 0xA478D36A62A861F4ull, 1, 1, {0x6771D08D041DEAF3ull, 0}},
};
#define DS_HUB_PKG_TYPES ((int)(sizeof kDsHubPkgTypes / sizeof kDsHubPkgTypes[0]))
/* a type's row in the table, NULL none */
static inline const DsHubPkgType* DsHubPkgTypeOf(uint64_t res)
{
    for (int i = 0; i < DS_HUB_PKG_TYPES; i++)
        if (kDsHubPkgTypes[i].res == res) return &kDsHubPkgTypes[i];
    return NULL;
}
/* pkgstep's plan for a type: its own packages, then the textures; the count (0: not in the table) */
static inline int DsHubPkgPlan(uint64_t res, uint64_t* out, int max)
{
    const DsHubPkgType* t = DsHubPkgTypeOf(res);
    int n = 0;
    if (!t) return 0;
    for (int i = 0; i < t->n && n < max; i++) out[n++] = t->pkg[i];
    for (int i = 0; i < DS_HUB_TEX_PKGS && n < max; i++) out[n++] = kDsHubTexPkgs[i];
    return n;
}
#define DS_HUB_PKG_WAIT 30.0f

/* "a b c": up to max hex ids (with or without 0x, digits only); the count, -1 bad */
static inline int DsHubHexList(const char* s, uint64_t* out, int max)
{
    int n = 0;
    while (*s)
    {
        while (*s == ' ') s++;
        if (!*s) break;
        const char* e = s;
        while (*e && *e != ' ') e++;
        size_t len = (size_t)(e - s);
        char h[24];
        if (n >= max || len > 18) return -1;
        memcpy(h, s, len);
        h[len] = 0;
        const char* p = (h[0] == '0' && (h[1] == 'x' || h[1] == 'X')) ? h + 2 : h;
        if (!*p || strlen(p) > 16 || strspn(p, "0123456789abcdefABCDEF") != strlen(p)) return -1;
        out[n++] = strtoull(p, NULL, 16);
        s = e;
    }
    return n;
}

#endif
