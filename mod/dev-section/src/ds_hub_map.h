/* 0.2.150 hub map (Backend, lead/hub-map/PLAN.md): the map pictures' sidecars, the world <-> screen transform, the
 * click-to-teleport rules (the wall's allowed area, the pad nudge) and the map view's layout. No HellForge calls here
 * (tests/test_ds_hub_map.c links it with ds_pads.c). Platform coordinates: m from the platform centre, +x east, +y north. */
#ifndef DS_HUB_MAP_H
#define DS_HUB_MAP_H

#include "ds_floor2k.h" /* the built wall: DS_F2K_APOTHEM, DS_F2K_WALL_THICK */
#include "ds_hub.h"
#include "ds_pads.h"

/* the two pictures (PLAN.md): world rects used when a sidecar is missing; a sidecar's own rect wins */
#define DS_MAP_VIEWS 2
#define DS_MAP_OCT 0
#define DS_MAP_HUB 1
static const char* const kDsMapName[DS_MAP_VIEWS] = {"octagon", "hub"};
static const float kDsMapDefaultHalf[DS_MAP_VIEWS] = {1024.0f, 320.0f};
#define DS_MAP_MAX_SIDE 4096u

/* a picture's sidecar: its pixel size and the world rect it covers (x0 west .. x1 east, y0 south .. y1 north; the
 * picture's row 0 is the north edge) */
typedef struct DsMapPic { uint32_t w, h; float x0, y0, x1, y1; } DsMapPic;

/* the number after "key": in a small JSON text (the first match), 1 found */
static inline int DsMapJsonNum(const char* js, const char* key, double* v)
{
    char k[48];
    snprintf(k, sizeof k, "\"%s\"", key);
    const char* p = strstr(js, k);
    if (!p) return 0;
    p += strlen(k);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return 0;
    p++;
    char* e = NULL;
    *v = strtod(p, &e);
    return e && e != p && isfinite(*v);
}
/* "key": [a, b, c, d] -> 4 numbers, 1 found */
static inline int DsMapJsonQuad(const char* js, const char* key, double out[4])
{
    char k[48];
    snprintf(k, sizeof k, "\"%s\"", key);
    const char* p = strstr(js, k);
    if (!p || !(p = strchr(p + strlen(k), '['))) return 0;
    p++;
    for (int i = 0; i < 4; i++)
    {
        char* e = NULL;
        out[i] = strtod(p, &e);
        if (!e || e == p || !isfinite(out[i])) return 0;
        p = e;
        while (*p == ' ' || *p == ',' || *p == '\r' || *p == '\n' || *p == '\t') p++;
    }
    return *p == ']';
}
/* "key": [a, b] -> 2 numbers, 1 found */
static inline int DsMapJsonPair(const char* js, const char* key, double out[2])
{
    char k[48];
    snprintf(k, sizeof k, "\"%s\"", key);
    const char* p = strstr(js, k);
    if (!p || !(p = strchr(p + strlen(k), '['))) return 0;
    p++;
    for (int i = 0; i < 2; i++)
    {
        char* e = NULL;
        out[i] = strtod(p, &e);
        if (!e || e == p || !isfinite(out[i])) return 0;
        p = e;
        while (*p == ' ' || *p == ',' || *p == '\r' || *p == '\n' || *p == '\t') p++;
    }
    return *p == ']';
}
/* "obj": {"x0": a, "x1": b, "y0": c, "y1": d} -> x0, y0, x1, y1 (any key order), 1 found */
static inline int DsMapJsonRect(const char* js, const char* obj, double out[4])
{
    char k[48], body[512];
    snprintf(k, sizeof k, "\"%s\"", obj);
    const char* p = strstr(js, k);
    const char* b = p ? strchr(p + strlen(k), '{') : NULL;
    const char* e = b ? strchr(b, '}') : NULL;
    if (!b || !e || (size_t)(e - b) >= sizeof body) return 0;
    memcpy(body, b, (size_t)(e - b));
    body[e - b] = 0;
    return DsMapJsonNum(body, "x0", &out[0]) && DsMapJsonNum(body, "y0", &out[1]) && DsMapJsonNum(body, "x1", &out[2]) && DsMapJsonNum(body, "y1", &out[3]);
}
/* a sidecar (the Compiler's hub-map/maps/ .json files): "size_px": [w, h] and "world_rect": {"x0", "x1", "y0", "y1"} (also read:
 * "width" / "height", "world_rect": [x_min, y_min, x_max, y_max], "x_min" .. "y_max"); "origin_corner" top-left = (x0, y1),
 * rows run south (row 0 = north). 1 good (and *why ""), 0 bad */
static inline int DsMapParseSidecar(const char* js, DsMapPic* p, const char** why)
{
    double w, h, r[4], wh[2];
    *why = "no \"size_px\" (or \"width\" / \"height\")";
    if (DsMapJsonPair(js, "size_px", wh)) { w = wh[0]; h = wh[1]; }
    else if (!DsMapJsonNum(js, "width", &w) || !DsMapJsonNum(js, "height", &h)) return 0;
    *why = "the origin corner is not the top left (rows must run south)";
    if (strstr(js, "\"origin_corner\"") && !strstr(js, "top-left")) return 0;
    *why = "width / height not 1 .. 4096";
    if (w < 1 || h < 1 || w > DS_MAP_MAX_SIDE || h > DS_MAP_MAX_SIDE || w != (uint32_t)w || h != (uint32_t)h) return 0;
    if (!DsMapJsonRect(js, "world_rect", r) && !DsMapJsonQuad(js, "world_rect", r)
        && !(DsMapJsonNum(js, "x_min", &r[0]) && DsMapJsonNum(js, "y_min", &r[1]) && DsMapJsonNum(js, "x_max", &r[2]) && DsMapJsonNum(js, "y_max", &r[3])))
    {
        *why = "no world rect (\"world_rect\": {x0, x1, y0, y1})";
        return 0;
    }
    *why = "the world rect is empty or past +-4000 m";
    if (!(r[2] > r[0]) || !(r[3] > r[1]) || fabs(r[0]) > 4000 || fabs(r[1]) > 4000 || fabs(r[2]) > 4000 || fabs(r[3]) > 4000) return 0;
    p->w = (uint32_t)w;
    p->h = (uint32_t)h;
    p->x0 = (float)r[0];
    p->y0 = (float)r[1];
    p->x1 = (float)r[2];
    p->y1 = (float)r[3];
    *why = "";
    return 1;
}
static inline void DsMapDefault(int view, DsMapPic* p)
{
    float r = kDsMapDefaultHalf[view];
    p->w = p->h = 0;
    p->x0 = p->y0 = -r;
    p->x1 = p->y1 = r;
}

/* world <-> screen through a box (screen units, y down): the rect's north edge at the box's top */
typedef struct DsMapBox { float x0, y0, x1, y1; } DsMapBox;
static inline void DsMapToScreen(const DsMapBox* b, const DsMapPic* p, float wx, float wy, float* sx, float* sy)
{
    *sx = b->x0 + (wx - p->x0) / (p->x1 - p->x0) * (b->x1 - b->x0);
    *sy = b->y0 + (p->y1 - wy) / (p->y1 - p->y0) * (b->y1 - b->y0);
}
static inline void DsMapToWorld(const DsMapBox* b, const DsMapPic* p, float sx, float sy, float* wx, float* wy)
{
    *wx = p->x0 + (sx - b->x0) / (b->x1 - b->x0) * (p->x1 - p->x0);
    *wy = p->y1 - (sy - b->y0) / (b->y1 - b->y0) * (p->y1 - p->y0);
}
static inline int DsMapInBox(const DsMapBox* b, float x, float y) { return x >= b->x0 && x <= b->x1 && y >= b->y0 && y <= b->y1; }
/* a point pinned to the box's edge (the player arrow off the map); 1 when it was pinned */
static inline int DsMapPin(const DsMapBox* b, float* x, float* y)
{
    int pin = 0;
    if (*x < b->x0) { *x = b->x0; pin = 1; }
    if (*x > b->x1) { *x = b->x1; pin = 1; }
    if (*y < b->y0) { *y = b->y0; pin = 1; }
    if (*y > b->y1) { *y = b->y1; pin = 1; }
    return pin;
}

/* ---- click-to-teleport (PLAN.md): inside the wall's inner face with a 2 m margin. The wall solids are centred on apothem
 * 999 and 2 m thick (ds_floor2k_table.h, DS_F2K_WALL_THICK): they span 998 .. 1000, so the inner face is at 998 (the
 * Tester's B1: 1000 is the octagon's border, which left a 0 m margin) */
#define DS_MAP_WALL_IN (DS_F2K_APOTHEM - DS_F2K_WALL_THICK) /* 998, from the live constants (the lead: so it can't drift) */
#define DS_MAP_MARGIN 2.0f
#define DS_MAP_LIM (DS_MAP_WALL_IN - DS_MAP_MARGIN)                 /* 996 */
#define DS_MAP_DIAG ((DS_MAP_WALL_IN - DS_MAP_MARGIN) * 1.41421356f) /* |x| + |y|: 1408.6 */
/* 1 allowed (*why ""), 0 not (and why, for the view's reason line) */
static inline int DsMapAllowed(float x, float y, const char** why)
{
    *why = "not a number";
    if (!isfinite(x) || !isfinite(y)) return 0;
    *why = "past the wall (2 m inside its inner face)";
    if (fabsf(x) > DS_MAP_LIM || fabsf(y) > DS_MAP_LIM || fabsf(x) + fabsf(y) > DS_MAP_DIAG) return 0;
    *why = "";
    return 1;
}

/* the trigger pads a click must not land on: the teleporter, the 20 return pads (turned), the lobby deck's 4 pads */
#define DS_MAP_NUDGE 3.0f
#define DS_MAP_PADS (1 + DS_HUB_DESTS_N + DS_PAD_COUNT)
typedef struct DsMapPad { const char* name; float x, y, half, yaw; } DsMapPad;
/* pad k (0 the teleporter, 1..DESTS_N the return pads (the lobby's row has none: half 0), then the lobby deck's) */
static inline DsMapPad DsMapPadAt(int k)
{
    DsMapPad p = {"", 0, 0, 0, 0};
    if (k == 0) { p.name = "the teleporter"; p.x = DS_HUB_TP_X; p.y = DS_HUB_TP_Y; p.half = DS_HUB_TP_HALF; return p; }
    if (k <= DS_HUB_DESTS_N)
    {
        const DsHubDest* d = &kDsHubDests[k - 1];
        p.name = d->name;
        if (!d->pad) return p;
        p.x = d->px;
        p.y = d->py;
        p.half = DS_HUB_RET_HALF;
        p.yaw = d->yaw;
        return p;
    }
    const DsPad* q = &kDsPads[k - 1 - DS_HUB_DESTS_N];
    p.name = q->name;
    p.x = q->cx;
    p.y = q->cy;
    p.half = DS_PAD_HALF;
    return p;
}
/* the first pad (x, y) is on, -1 none */
static inline int DsMapOnPad(float x, float y)
{
    for (int k = 0; k < DS_MAP_PADS; k++)
    {
        DsMapPad p = DsMapPadAt(k);
        if (p.half > 0 && DsHubInsideYaw(x, y, p.x, p.y, p.half, p.yaw)) return k;
    }
    return -1;
}
/* a target on a pad is moved 3 m from that pad's centre, along centre -> target (from the platform centre when the
 * target is the pad's centre), up to 4 times (it must not land on the next pad); *pad the first pad hit (-1 none);
 * 1 when the final spot is on no pad */
static inline int DsMapNudge(float x, float y, float* ox, float* oy, int* pad)
{
    *pad = DsMapOnPad(x, y);
    for (int i = 0; i < 4; i++)
    {
        int k = DsMapOnPad(x, y);
        if (k < 0) { *ox = x; *oy = y; return 1; }
        DsMapPad p = DsMapPadAt(k);
        float dx = x - p.x, dy = y - p.y, r = hypotf(dx, dy);
        if (r < 1e-3f) { dx = p.x; dy = p.y; r = hypotf(dx, dy); }
        if (r < 1e-3f) { dx = 0; dy = 1; r = 1; }
        x = p.x + dx / r * DS_MAP_NUDGE;
        y = p.y + dy / r * DS_MAP_NUDGE;
    }
    *ox = x;
    *oy = y;
    return DsMapOnPad(x, y) < 0;
}

/* ---- the map view (screen units, 1080 high): the map box on the left, the buttons and the readout on the right */
typedef struct DsMapLayout { DsMapBox panel, map, toggle, back, close; float info_x, info_y; } DsMapLayout;
static inline void DsMapLayoutFor(float width, DsMapLayout* l)
{
    float side = 900, pw = side + 40 + 320 + 40, ph = side + 80;
    if (pw > width - 20) { side -= pw - (width - 20); pw = width - 20; }
    float x0 = (width - pw) * 0.5f, y0 = (1080 - ph) * 0.5f;
    l->panel = (DsMapBox){x0, y0, x0 + pw, y0 + ph};
    l->map = (DsMapBox){x0 + 40, y0 + 40, x0 + 40 + side, y0 + 40 + side};
    float bx = l->map.x1 + 40;
    l->toggle = (DsMapBox){bx, y0 + 40, bx + 320, y0 + 104};
    l->back = (DsMapBox){bx, y0 + 120, bx + 320, y0 + 184};
    l->close = (DsMapBox){bx, y0 + 200, bx + 320, y0 + 264};
    l->info_x = bx;
    l->info_y = y0 + 300;
}
enum { DS_MAP_HIT_NONE = -1, DS_MAP_HIT_MAP, DS_MAP_HIT_TOGGLE, DS_MAP_HIT_BACK, DS_MAP_HIT_CLOSE };
static inline int DsMapHit(const DsMapLayout* l, float x, float y)
{
    if (DsMapInBox(&l->map, x, y)) return DS_MAP_HIT_MAP;
    if (DsMapInBox(&l->toggle, x, y)) return DS_MAP_HIT_TOGGLE;
    if (DsMapInBox(&l->back, x, y)) return DS_MAP_HIT_BACK;
    if (DsMapInBox(&l->close, x, y)) return DS_MAP_HIT_CLOSE;
    return DS_MAP_HIT_NONE;
}

/* the area labels on the HUB view, in kDsHubUnits' order, with their offsets from the area's centre (m): the small
 * areas' names sit outside them so none overlap (the Designer's HUB preview: LOOKOUT TOWER over PARTICLE ROOM, AUDIO ROOM
 * near). The teleporter's (last) is not drawn: it is its pad. The OCTAGON view draws only the biome names and "HUB". */
typedef struct DsMapLabel { const char* text; float dx, dy; } DsMapLabel;
static const DsMapLabel kDsMapLabels[DS_HUB_UNITS_N] = {
    {"GUN RANGE", 0, 0}, {"FIELD RANGE", 0, 0}, {"ENEMY LINE-UP", 0, 0}, {"FRIENDLY LINE-UP", 0, 0}, {"POI SPAWN", 0, 0}, {"POI LINE-UP", 0, 0},
    {"POI LINE-UP SOUTH", 0, 0}, {"PARTICLE ROOM", 0, 0}, {"AUDIO ROOM", 0, -30}, {"LOOKOUT TOWER", 0, 25},
    {"RACE START", 0, 0}, {"", 0, 0}};
#define DS_MAP_LABEL_HUB 16.0f /* the HUB view's label size (units) */
/* a label's box estimate at `size` units (0.6 x size per letter, 1.2 x size high), centred on (sx, sy) */
static inline DsMapBox DsMapLabelBox(const char* text, float size, float sx, float sy)
{
    float w = 0.6f * size * (float)strlen(text), h = 1.2f * size;
    return (DsMapBox){sx - w / 2, sy - h / 2, sx + w / 2, sy + h / 2};
}

/* a "nice" scale-bar length (1, 2 or 5 x 10^n m) close to `target` m */
static inline float DsMapNiceLen(float target)
{
    if (!(target > 0)) return 1;
    float e = powf(10.0f, floorf(log10f(target))), m = target / e;
    return (m < 1.5f ? 1 : m < 3.5f ? 2 : m < 7.5f ? 5 : 10) * e;
}

#endif
