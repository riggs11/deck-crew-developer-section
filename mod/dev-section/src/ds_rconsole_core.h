/* 0.2.152b the TARGET DEPLOYMENT console (Backend, lead/ranges/PLAN.md 2): the data-independent rules. No HellForge calls
 * (tests/test_ds_rconsole.c links it). Screen units: HfDraw's (height 1080, width d->width). Platform metres. */
#ifndef DS_RCONSOLE_CORE_H
#define DS_RCONSOLE_CORE_H

#include <math.h>
#include <stdint.h>
#include "ds_hub.h"       /* kDsHubPkgTypes (the Terminids), DsHubPkgPlan */
#include "ds_rconsole.h"
#include "ds_ranges.h"

#define DS_RC_LIST_ROWS 12
#define DS_RC_AMOUNT_MAX 12
#define DS_RC_PAD_HALF 1.5f       /* the console's stand-on square: 3 x 3 m around it */
static const float kDsRcConsole[2][2] = {{-5.0f, 77.5f}, {79.0f, -19.5f}}; /* gun, vehicle (ranges.json island / control_hut) */
static const int kDsRcDist[2][6] = {{10, 20, 30, 50, 100, 150}, {50, 100, 150, 0, 0, 0}};
static const int kDsRcDists[2] = {6, 3};
static const int kDsRcLanes[2] = {8, 4};  /* the gun range: its long section's 8 lanes; the vehicle range: its 4 */
static const int kDsRcCap[2] = {DS_RG_MAX_ACTIVE_GUN, DS_RG_MAX_ACTIVE_VEHICLE};

/* the types of a faction: the Terminids are kDsHubPkgTypes, the others kDsRcTypes' rows of that faction */
static inline int DsRcCount(int f)
{
    if (f == DS_RC_TERMINIDS) return DS_HUB_PKG_TYPES;
    int n = 0;
    for (int i = 0; i < DS_RC_TYPES; i++) n += kDsRcTypes[i].faction == f;
    return n;
}
static inline const DsRcType* DsRcRow(int f, int i)
{
    for (int k = 0, n = 0; k < DS_RC_TYPES; k++)
        if (kDsRcTypes[k].faction == f && n++ == i) return &kDsRcTypes[k];
    return 0;
}
static inline uint64_t DsRcRes(int f, int i) { return f == DS_RC_TERMINIDS ? (i >= 0 && i < DS_HUB_PKG_TYPES ? kDsHubPkgTypes[i].res : 0) : DsRcRow(f, i) ? DsRcRow(f, i)->res : 0; }
static inline const char* DsRcName(int f, int i) { return f == DS_RC_TERMINIDS ? (i >= 0 && i < DS_HUB_PKG_TYPES ? kDsHubPkgTypes[i].name : "?") : DsRcRow(f, i) ? DsRcRow(f, i)->name : "?"; }
/* the packages to load, in order: the faction's first (textures / effects), then the type's own; the Terminids as pkgstep */
static inline int DsRcPlan(int f, int i, uint64_t* out, int max)
{
    if (f == DS_RC_TERMINIDS) return DsHubPkgPlan(DsRcRes(f, i), out, max);
    const DsRcType* t = DsRcRow(f, i);
    int n = 0;
    if (!t) return 0;
    for (int k = 0; k < 3 && kDsRcFactionPkgs[f][k] && n < max; k++) out[n++] = kDsRcFactionPkgs[f][k];
    for (int k = 0; k < 3 && t->pkg[k] && n < max; k++)
    {
        int dup = 0;
        for (int j = 0; j < n; j++) dup |= out[j] == t->pkg[k];
        if (!dup) out[n++] = t->pkg[k];
    }
    return n;
}

/* the request the screen (the render thread) hands the game thread: one LONG */
enum { DS_RC_ACT_NONE, DS_RC_ACT_SPAWN, DS_RC_ACT_CLEAR, DS_RC_ACT_EXIT };
typedef struct DsRcReq { int act, range, faction, type, dist, lane, amount, passive; } DsRcReq;
static inline int32_t DsRcPack(const DsRcReq* r)
{
    return (int32_t)((uint32_t)(r->act & 3) | (uint32_t)(r->range & 1) << 2 | (uint32_t)(r->faction & 3) << 3 | (uint32_t)(r->type & 127) << 5
        | (uint32_t)(r->dist & 7) << 12 | (uint32_t)(r->lane & 15) << 15 | (uint32_t)(r->amount & 31) << 19 | (uint32_t)(r->passive & 1) << 24);
}
static inline void DsRcUnpack(int32_t v, DsRcReq* r)
{
    uint32_t u = (uint32_t)v;
    r->act = u & 3; r->range = u >> 2 & 1; r->faction = u >> 3 & 3; r->type = u >> 5 & 127;
    r->dist = u >> 12 & 7; r->lane = u >> 15 & 15; r->amount = u >> 19 & 31; r->passive = u >> 24 & 1;
}
/* 1: the request names a real type, distance, lane and amount for its range */
static inline int DsRcValid(const DsRcReq* r)
{
    if (r->range < 0 || r->range > 1 || r->faction < 0 || r->faction >= DS_RC_FACTIONS) return 0;
    if (r->act == DS_RC_ACT_SPAWN)
        return r->type >= 0 && r->type < DsRcCount(r->faction) && r->dist >= 0 && r->dist < kDsRcDists[r->range] && r->lane >= 0
            && r->lane <= kDsRcLanes[r->range] && r->amount >= 1 && r->amount <= DS_RC_AMOUNT_MAX;
    return r->act == DS_RC_ACT_CLEAR || r->act == DS_RC_ACT_EXIT;
}

/* the k-th of n spawn spots for a mark: a grid across the lane (AUTO: the whole long section / all 4 lanes), 1.5 / 2 m in
 * from its edges, columns 2.5 m apart, rows 3 m further down range; the gun range from 2.5 m past the mark (between the
 * pop-up rows), the vehicle range from 12 m short of it (in front of the target walls and hulks). Facing the firing line:
 * *yaw (deg). */
static inline void DsRcSpot(int range, int lane, int dist_m, int k, int n, float* x, float* y, float* yaw)
{
    float a, b;
    if (range == 0) { a = lane ? -2.0f + (lane - 1) * 6.5f : -2.0f; b = lane ? a + 6.5f : 50.0f; a += 1.5f; b -= 1.5f; }
    else { a = lane ? -72.0f + (lane - 1) * 36.0f : -72.0f; b = lane ? a + 36.0f : 72.0f; a += 2.0f; b -= 2.0f; }
    int cap = (int)floorf((b - a) / 2.5f) + 1, row = k / cap, col = k % cap, in_row = n - row * cap < cap ? n - row * cap : cap;
    /* a lone one: the lane edge on the gun range (its centre is the pop-up targets' column), the middle on the vehicle range */
    float across = in_row <= 1 ? (range == 0 && lane ? a : (a + b) / 2) : a + (b - a) * (float)col / (float)(in_row - 1);
    if (range == 0)
    {
        /* 0.2.152e: the staggered pop-ups stand off the lane centre: each row steps down range (0.5 m at a time) until it is
         * 1.6 m clear of every pop-up across its width; the next row starts 3 m behind it, so rows never merge */
        float yy = 80.0f + dist_m + 2.5f;
        for (int r = 0; r <= row; r++)
        {
            if (r) yy += 3.0f;
            for (int tries = 0, near = 1; near && tries < 20; tries++)
            {
                near = 0;
                for (int i = 0; i < DS_RG_LANES && !near; i++)
                    for (int m = 0; m < kDsRgLanes[i].targets && !near; m++)
                        near = kDsRgLanes[i].range == 0 && kDsRgLanes[i].tx[m] > a - 1.6f && kDsRgLanes[i].tx[m] < b + 1.6f && fabsf(kDsRgLanes[i].ty[m] - yy) < 1.6f;
                if (near) yy += 0.5f;
            }
        }
        *x = across;
        *y = yy;
        *yaw = -90.0f;
    }
    else { *y = across; *x = 110.0f + dist_m - 12.0f + row * 3.0f; *yaw = 180.0f; }
}

/* the screen's layout */
typedef struct DsRcBox { float x0, y0, x1, y1; } DsRcBox;
enum { DS_RC_HIT_TAB = 0, DS_RC_HIT_LIST = 4, DS_RC_HIT_DIST = DS_RC_HIT_LIST + DS_RC_LIST_ROWS, DS_RC_HIT_LANE = DS_RC_HIT_DIST + 6,
       DS_RC_HIT_MINUS = DS_RC_HIT_LANE + 9, DS_RC_HIT_PLUS, DS_RC_HIT_HOSTILE, DS_RC_HIT_PASSIVE, DS_RC_HIT_SPAWN, DS_RC_HIT_CLEAR, DS_RC_HIT_EXIT,
       DS_RC_HITS };
typedef struct DsRcLayout { DsRcBox panel, header, list, box[DS_RC_HITS]; float title_x, title_y, footer_y; } DsRcLayout;
static inline DsRcBox DsRcB(float x0, float y0, float x1, float y1) { DsRcBox b = {x0, y0, x1, y1}; return b; }
static inline void DsRcLayoutFor(float width, int range, DsRcLayout* l)
{
    float x0 = width / 2 - 600, x1 = width / 2 + 600, y0 = 150, y1 = 930;
    l->panel = DsRcB(x0, y0, x1, y1);
    l->header = DsRcB(x0, y0, x1, y0 + 64);
    l->title_x = x0 + 24;
    l->title_y = y0 + 32;
    l->footer_y = y1 - 30;
    for (int t = 0; t < 4; t++) l->box[DS_RC_HIT_TAB + t] = DsRcB(x0 + 20 + t * 140, y0 + 84, x0 + 150 + t * 140, y0 + 130);
    l->list = DsRcB(x0 + 20, y0 + 146, x0 + 580, y0 + 146 + DS_RC_LIST_ROWS * 46);
    for (int r = 0; r < DS_RC_LIST_ROWS; r++) l->box[DS_RC_HIT_LIST + r] = DsRcB(x0 + 20, y0 + 146 + r * 46, x0 + 580, y0 + 188 + r * 46);
    float rx = x0 + 620, rw = x1 - 20 - rx;
    for (int i = 0; i < 6; i++)
        l->box[DS_RC_HIT_DIST + i] = i < kDsRcDists[range] ? DsRcB(rx + i * (rw / 6), y0 + 120, rx + (i + 1) * (rw / 6) - 8, y0 + 170) : DsRcB(0, 0, 0, 0);
    for (int i = 0; i < 9; i++)
        l->box[DS_RC_HIT_LANE + i] = i <= kDsRcLanes[range] ? DsRcB(rx + i * (rw / 9), y0 + 220, rx + (i + 1) * (rw / 9) - 6, y0 + 270) : DsRcB(0, 0, 0, 0);
    l->box[DS_RC_HIT_MINUS] = DsRcB(rx, y0 + 320, rx + 70, y0 + 370);
    l->box[DS_RC_HIT_PLUS] = DsRcB(rx + 200, y0 + 320, rx + 270, y0 + 370);
    l->box[DS_RC_HIT_HOSTILE] = DsRcB(rx, y0 + 420, rx + rw / 2 - 8, y0 + 470);
    l->box[DS_RC_HIT_PASSIVE] = DsRcB(rx + rw / 2, y0 + 420, rx + rw, y0 + 470);
    l->box[DS_RC_HIT_SPAWN] = DsRcB(rx, y0 + 520, rx + rw, y0 + 584);
    l->box[DS_RC_HIT_CLEAR] = DsRcB(rx, y0 + 604, rx + rw, y0 + 660);
    l->box[DS_RC_HIT_EXIT] = DsRcB(rx, y0 + 680, rx + rw, y0 + 736);
}
static inline int DsRcHit(const DsRcLayout* l, float x, float y)
{
    for (int i = 0; i < DS_RC_HITS; i++)
    {
        const DsRcBox* b = &l->box[i];
        if (b->x1 > b->x0 && x >= b->x0 && x <= b->x1 && y >= b->y0 && y <= b->y1) return i;
    }
    return -1;
}

#endif
