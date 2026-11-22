/* 0.2.152a the ranges' pop-up targets and lane panels (Backend, lead/ranges/PLAN.md): the data-independent rules. No
 * HellForge calls here (tests/test_ds_ranges.c links it). Platform metres, z 0 = the walk surface; yaw in degrees,
 * counter-clockwise from +x (as the map marker's). */
#ifndef DS_RANGES_CORE_H
#define DS_RANGES_CORE_H

#include <math.h>
#include <stdint.h>
#include "ds_ranges.h"

#define DS_RN_FACE_TOL 60.0f  /* deg: a press counts only facing the panel within this (the lead: +-60) */
#define DS_RN_DEBOUNCE 0.3f   /* s between two accepted presses (key repeat) */
#define DS_RN_RESET 3.0f      /* s a hit target stays down while its lane is on (Riggs) */
#define DS_RN_DOWN_Z -3.0f    /* m: a target "down" is moved this far under the walk surface */
#define DS_RN_LEVEL_Z 1.0f    /* m: a press counts only from the range floor (not the tower, not a roof) */

/* a - b folded into -180..180 */
static inline float DsRnAngDiff(float a, float b)
{
    float d = fmodf(a - b + 540.0f, 360.0f) - 180.0f;
    return d < -180.0f ? d + 360.0f : d;
}

/* the lane whose panel a player at (x, y, z over the surface) facing yaw is pressing: inside its zone, on the floor, facing
 * the panel within DS_RN_FACE_TOL; -1 none (*why says which rule refused the nearest one) */
static inline int DsRnLaneAt(float x, float y, float z, float yaw, const char** why)
{
    *why = "not in any lane panel's zone";
    if (fabsf(z) > DS_RN_LEVEL_Z) { *why = "not on the range floor"; return -1; }
    for (int i = 0; i < DS_RG_LANES; i++)
    {
        const DsRgLane* l = &kDsRgLanes[i];
        if (x < l->zx0 || x > l->zx1 || y < l->zy0 || y > l->zy1) continue;
        if (l->face_check && fabsf(DsRnAngDiff(yaw, l->face)) > DS_RN_FACE_TOL) { *why = "in a zone, not facing its panel"; continue; } /* 0.2.152i: the booths need no facing */
        *why = "OK";
        return i;
    }
    return -1;
}

/* 0.2.152i: the console whose E zone a player at (x, y, z) facing yaw is in (facing the console within DS_RN_FACE_TOL); -1 none */
static inline int DsRnConsoleAt(float x, float y, float z, float yaw)
{
    if (fabsf(z) > DS_RN_LEVEL_Z) return -1;
    for (int i = 0; i < 2; i++)
    {
        const DsRgConsole* c = &kDsRgConsoles[i];
        if (x >= c->zx0 && x <= c->zx1 && y >= c->zy0 && y <= c->zy1 && fabsf(DsRnAngDiff(yaw, c->face)) <= DS_RN_FACE_TOL) return c->range;
    }
    return -1;
}

/* the first spot index of lane i in the flat spot table (lanes in order, their targets in order) */
static inline int DsRnSpotBase(int lane)
{
    int n = 0;
    for (int i = 0; i < lane && i < DS_RG_LANES; i++) n += kDsRgLanes[i].targets;
    return n;
}

/* a pop-up target's rule each tick: a hit sends it down for DS_RN_RESET s; otherwise it stands up while its lane is on.
 * Returns the wanted pose: 1 up, 0 down. */
typedef struct DsRnSpot
{
    float down_t;   /* s left down after a hit */
    int hit;        /* a hit came (the damage listener), not yet applied */
} DsRnSpot;
static inline int DsRnSpotStep(DsRnSpot* s, int lane_on, float dt)
{
    if (s->hit) { s->hit = 0; s->down_t = DS_RN_RESET; return 0; }
    if (s->down_t > 0) { s->down_t -= dt; if (s->down_t > 0) return 0; s->down_t = 0; }
    return lane_on != 0;
}

/* the press debounce: 1 when a press at now_s is accepted (and *last_s moves to it) */
static inline int DsRnDebounce(double* last_s, double now_s)
{
    if (now_s - *last_s < DS_RN_DEBOUNCE) return 0;
    *last_s = now_s;
    return 1;
}

/* the co-op press message (a joiner's press goes to the host, which owns the targets) and the host's shared lane row */
#define DS_RN_MSG_MAGIC 0x52474E4Cu       /* "LNGR" */
#define DS_RN_SHARE_KEY 0x5253484152454E00ull /* + lane: the lane's row */
typedef struct DsRnMsg { uint32_t magic, lane; } DsRnMsg;
typedef struct DsRnRow { uint32_t on, hits, up_mask, spawned; } DsRnRow;

#endif
