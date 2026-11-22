/* 0.2.151 hub walls / community wall / tower (Backend, lead/hub-walls/PLAN.md): the data-independent geometry. The boxes
 * themselves come from the generated ds_hub_walls.h (layout.json "hub_walls", the Designer). No HellForge calls here
 * (tests/test_ds_hub_walls.c links it). Platform coordinates: m from the platform centre, +x east, +y north; z above the
 * walk surface. */
#ifndef DS_HUB_WALLS_CORE_H
#define DS_HUB_WALLS_CORE_H

#include <math.h>
#include <stdint.h>
#include <string.h>
#include "ds_floor2k.h" /* the collider box: DS_F2K_BOX_HX / HY / HZ / R */
#include "ds_floor_probe.h" /* DsFpPose3 */
#include "ds_pads.h" /* 0.2.151f DsPadState (DsHwLiftArrive) */

enum { DS_HW_WALL, DS_HW_BACKSTOP, DS_HW_ROOF, DS_HW_FLIGHT, DS_HW_LANDING, DS_HW_DECK, DS_HW_RAILING, DS_HW_COMMUNITY, DS_HW_PROP /* 0.2.151b the re-dress solids */,
       DS_HW_WIRE /* 0.2.151b the razorwire's own game rods (kDsHwWireRods): checks only, never in kDsHwBoxes */, DS_HW_KINDS };
#define DS_HW_KIND_NAMES {"wall face", "backstop face", "roof", "flight", "landing", "deck", "railing face", "community wall face", "re-dress solid top", "razorwire rod"}
#ifndef DS_HW_RAY_SOLIDS
#define DS_HW_RAY_SOLIDS NULL, 0 /* 0.2.151f the solids besides the table the read-back rays must miss (0.2.151b: the razorwire rods) */
#endif
#define DS_HW_MIN_THICK 0.5f   /* collision at least this thick (the plan) */
#define DS_HW_SEAM_MAX 0.02f   /* a walkable seam may step at most 2 cm */
#define DS_HW_CLEAR 1.5f       /* arrivals, pads and click targets keep this far from every box */
#define DS_HW_PLAYER_R 0.5f    /* the flood fill's player radius */

/* a collision box: its centre (z above the walk surface), half sizes along its own length / thickness / height,
 * yaw about z, then pitch about its own width axis (flights: + raises its +length end) */
typedef struct DsHwBox { float cx, cy, cz, hl, ht, hh, yaw, pitch; int kind; short area; } DsHwBox;

/* the box's local axes in the world: e_l (length), e_t (thickness), e_h (height) */
static inline void DsHwAxes(const DsHwBox* b, float el[3], float et[3], float eh[3])
{
    float y = b->yaw * 0.01745329f, p = b->pitch * 0.01745329f, cy = cosf(y), sy = sinf(y), cp = cosf(p), sp = sinf(p);
    el[0] = cy * cp; el[1] = sy * cp; el[2] = sp;
    et[0] = -sy; et[1] = cy; et[2] = 0;
    eh[0] = -cy * sp; eh[1] = -sy * sp; eh[2] = cp;
}

/* the collider's spawn pose: PLAT_COLLIDER (DS_F2K_BOX_*) scaled to the box, turned, at the surface + cz */
static inline void DsHwPose(const DsHwBox* b, float ox, float oy, float surface, float out[16])
{
    float el[3], et[3], eh[3];
    DsHwAxes(b, el, et, eh);
    float sl = b->hl / DS_F2K_BOX_HX, st = b->ht / (DS_F2K_BOX_HY + DS_F2K_BOX_R), sh = b->hh / (DS_F2K_BOX_HZ + DS_F2K_BOX_R);
    const float m[16] = {el[0] * sl, el[1] * sl, el[2] * sl, 0, et[0] * st, et[1] * st, et[2] * st, 0, eh[0] * sh, eh[1] * sh, eh[2] * sh, 0,
        ox + b->cx, oy + b->cy, surface + b->cz, 1};
    memcpy(out, m, sizeof m);
}

/* a world point in the box's frame (u along, v across, w up); 1 inside (within eps) */
static inline int DsHwLocal(const DsHwBox* b, float x, float y, float z, float* u, float* v, float* w)
{
    float el[3], et[3], eh[3], d[3] = {x - b->cx, y - b->cy, z - b->cz};
    DsHwAxes(b, el, et, eh);
    *u = d[0] * el[0] + d[1] * el[1] + d[2] * el[2];
    *v = d[0] * et[0] + d[1] * et[1] + d[2] * et[2];
    *w = d[0] * eh[0] + d[1] * eh[1] + d[2] * eh[2];
    return fabsf(*u) <= b->hl && fabsf(*v) <= b->ht && fabsf(*w) <= b->hh;
}
static inline int DsHwInside(const DsHwBox* b, float x, float y, float z, float eps)
{
    float u, v, w;
    DsHwLocal(b, x, y, z, &u, &v, &w);
    return fabsf(u) <= b->hl + eps && fabsf(v) <= b->ht + eps && fabsf(w) <= b->hh + eps;
}

/* the horizontal distance from (x, y) to the box's footprint (its projection on the ground; 0 inside) */
static inline float DsHwDist2D(const DsHwBox* b, float x, float y)
{
    float el[3], et[3], eh[3];
    DsHwAxes(b, el, et, eh);
    /* footprint half sizes along the turned plan axes: length projects by cos(pitch) plus the height's lean */
    float cp = cosf(b->pitch * 0.01745329f), sp = fabsf(sinf(b->pitch * 0.01745329f));
    float hu = b->hl * cp + b->hh * sp, hv = b->ht;
    float yaw = b->yaw * 0.01745329f, c = cosf(yaw), s = sinf(yaw), dx = x - b->cx, dy = y - b->cy;
    float u = fabsf(c * dx + s * dy) - hu, v = fabsf(-s * dx + c * dy) - hv;
    float ou = u > 0 ? u : 0, ov = v > 0 ? v : 0;
    return sqrtf(ou * ou + ov * ov);
}

/* the box's top surface z (above the walk surface) at (x, y) when (x, y) is over its top face; NAN otherwise. A vertical
 * ray from above at (x, y) hits it here (pitched flights: the top plane). */
static inline float DsHwTopZ(const DsHwBox* b, float x, float y)
{
    float el[3], et[3], eh[3];
    DsHwAxes(b, el, et, eh);
    /* the top face: c + hh * eh + u el + v et; solve the plan position for (u, v) */
    float tx = b->cx + b->hh * eh[0], ty = b->cy + b->hh * eh[1], tz = b->cz + b->hh * eh[2];
    float dx = x - tx, dy = y - ty;
    float det = el[0] * et[1] - el[1] * et[0];
    if (fabsf(det) < 1e-6f) return NAN;
    float u = (dx * et[1] - dy * et[0]) / det, v = (el[0] * dy - el[1] * dx) / det;
    if (fabsf(u) > b->hl || fabsf(v) > b->ht) return NAN;
    return tz + u * el[2] + v * et[2];
}

/* a downward ray from (x, y, z0): the first box top under z0 among n boxes (NAN none); *which the box */
static inline float DsHwRayDown(const DsHwBox* bs, int n, float x, float y, float z0, int* which)
{
    float best = NAN;
    *which = -1;
    for (int i = 0; i < n; i++)
    {
        float z = DsHwTopZ(&bs[i], x, y);
        if (isnan(z) || z > z0) continue;
        if (isnan(best) || z > best) { best = z; *which = i; }
    }
    return best;
}

/* the step between a flight's top end and the next landing (or the landing and the next flight's bottom), on the
 * analytic tops, sampled across the width at the seam line x, y; the largest |dz| */
static inline float DsHwSeamStep(const DsHwBox* a, const DsHwBox* b, float x, float y)
{
    float za = DsHwTopZ(a, x, y), zb = DsHwTopZ(b, x, y);
    if (isnan(za) || isnan(zb)) return 99;
    return fabsf(za - zb);
}

/* the box's bottom z (above the surface) at (x, y) when over its footprint (pitched: under its top plane), else NAN */
static inline float DsHwBottomZ(const DsHwBox* b, float x, float y)
{
    float top = DsHwTopZ(b, x, y);
    if (isnan(top)) return NAN;
    return top - 2.0f * b->hh / cosf(b->pitch * 0.01745329f);
}
/* the clearance of a standing spot (x, y) from a box: its plan distance, or a large number when the box cannot touch a
 * Helldiver there - a roof, or a box whose bottom over that spot is above DS_HW_HEAD (a flight / deck overhead) */
#define DS_HW_HEAD 2.5f
static inline float DsHwClearAt(const DsHwBox* b, float x, float y)
{
    if (b->kind == DS_HW_ROOF) return 1e9f;
    float d = DsHwDist2D(b, x, y);
    /* the box's bottom over the footprint point nearest (x, y) (just inside it): overhead there means overhead here */
    float yaw = b->yaw * 0.01745329f, c = cosf(yaw), s = sinf(yaw), cp = cosf(b->pitch * 0.01745329f), sp = fabsf(sinf(b->pitch * 0.01745329f));
    float hu = b->hl * cp + b->hh * sp, hv = b->ht, dx = x - b->cx, dy = y - b->cy;
    float u = c * dx + s * dy, v = -s * dx + c * dy;
    u = fmaxf(-hu * 0.999f, fminf(hu * 0.999f, u));
    v = fmaxf(-hv * 0.999f, fminf(hv * 0.999f, v));
    float bot = DsHwBottomZ(b, b->cx + c * u - s * v, b->cy + s * u + c * v);
    if (!isnan(bot) && bot > DS_HW_HEAD) return 1e9f;
    return d;
}
/* the least clearance over n boxes, *which the nearest */
static inline float DsHwClearAll(const DsHwBox* bs, int n, float x, float y, int* which)
{
    float best = 1e9f;
    *which = -1;
    for (int i = 0; i < n; i++)
    {
        float c = DsHwClearAt(&bs[i], x, y);
        if (c < best) { best = c; *which = i; }
    }
    return best;
}

/* ---- the flood fill (tests): a grid over +-half m at cell m; blocked where a box's footprint (inflated by r) covers the
 * cell and the box reaches walking height (its bottom under 2 m and its top over 0.3 m above the surface there) */
static inline int DsHwBlocks(const DsHwBox* b, float x, float y, float r)
{
    if (DsHwDist2D(b, x, y) > r) return 0;
    if (b->kind == DS_HW_ROOF) return 0; /* a roof is overhead */
    float bottom = b->cz - b->hh * cosf(b->pitch * 0.01745329f), top = DsHwTopZ(b, x, y);
    if (b->kind == DS_HW_FLIGHT || b->kind == DS_HW_LANDING || b->kind == DS_HW_DECK) return 0; /* walkable: the ramp watch tests those */
    (void)top;
    return bottom < 2.0f;
}

/* ---- 0.2.151f the read-back rays (Tester B2 / B5): one emitter, used by HwCheck in game and by the tests. Every candidate
 * ray is cast here against the whole table (plus extra solids: the 0.2.151b razorwire rods); a ray is emitted only when
 * the FIRST thing it meets is its own box, at the distance it wants (2 cm). A face whose rays all meet something else (a
 * jamb half under its upper half, a post under a roof, a wall stub beside a jamb) gets no ray, and is counted as skipped.
 * - walls / backstops / community walls / railings: one horizontal ray onto each face across the box's THIN axis (B2: the
 *   landing rails are longer across than along), from 1.5 m out, at 1 m (railings: their middle); the centre, else 60 %
 *   along the face either way;
 * - roofs: one ray up from 2 m into the bottom (the centre, else 60 % out);
 * - flights: 3 rays down at 1/4, 1/2, 3/4 from 1.5 m over the top (all three, for the slope, or none);
 * - landings / the bridge / the deck / everything else (0.2.151b's re-dress solids): one ray down onto the top from 1.5 m
 *   (the centre, else the first of 8 points 60 % out);
 * - a top within DS_HW_FLOOR_TOL of the walk surface (tower_landing0, flush with the floor) gets NO down ray: the floor
 *   (not in the table) answers it at the same distance, so it could not tell the box from the floor (Tester). Skipped and
 *   counted; node 0 still reads the unit back. */
static const char* const kDsHwKindName[DS_HW_KINDS] = DS_HW_KIND_NAMES;
typedef struct DsHwRay { float o[3], d[3], reach, want; short box; char kind, seq; } DsHwRay; /* o: platform x / y, z over the surface */
#define DS_HW_RAY_TOL 0.02f
#define DS_HW_RAYS_MAX 8
#define DS_HW_FLOOR_TOL 0.05f /* a down ray's hit this near the walk surface could be the floor */

/* the ray o + t d (d a unit vector) against box b: the entry t in [0, reach] (0: it starts inside), else NAN */
static inline float DsHwRayHit(const DsHwBox* b, const float o[3], const float d[3], float reach)
{
    float el[3], et[3], eh[3], p[3] = {o[0] - b->cx, o[1] - b->cy, o[2] - b->cz};
    DsHwAxes(b, el, et, eh);
    const float* ax[3] = {el, et, eh};
    const float half[3] = {b->hl, b->ht, b->hh};
    float t0 = 0, t1 = reach;
    for (int a = 0; a < 3; a++)
    {
        float po = p[0] * ax[a][0] + p[1] * ax[a][1] + p[2] * ax[a][2], dd = d[0] * ax[a][0] + d[1] * ax[a][1] + d[2] * ax[a][2];
        if (fabsf(dd) < 1e-9f) { if (fabsf(po) > half[a]) return NAN; continue; }
        float ta = (-half[a] - po) / dd, tb = (half[a] - po) / dd;
        if (ta > tb) { float s = ta; ta = tb; tb = s; }
        if (ta > t0) t0 = ta;
        if (tb < t1) t1 = tb;
        if (t0 > t1) return NAN;
    }
    return t0;
}

/* the first solid the ray meets: its index (extras: n + k), -1 none; *t its distance */
static inline int DsHwRayFirst(const DsHwBox* bs, int n, const DsHwBox* xs, int nx, const float o[3], const float d[3], float reach, float* t)
{
    int who = -1;
    *t = NAN;
    for (int k = 0; k < n + nx; k++)
    {
        float h = DsHwRayHit(k < n ? &bs[k] : &xs[k - n], o, d, reach);
        if (!isnan(h) && (who < 0 || h < *t)) { who = k; *t = h; }
    }
    return who;
}

static inline int DsHwRayTry(const DsHwBox* bs, int n, const DsHwBox* xs, int nx, int i, DsHwRay* r)
{
    float t;
    return DsHwRayFirst(bs, n, xs, nx, r->o, r->d, r->reach, &t) == i && fabsf(t - r->want) <= DS_HW_RAY_TOL;
}

/* box i's read-back rays into out (at most DS_HW_RAYS_MAX); *skipped = the rays it could not have (no reachable point) */
static inline int DsHwReadRays(const DsHwBox* bs, int n, const DsHwBox* xs, int nx, int i, DsHwRay* out, int* skipped)
{
    const DsHwBox* b = &bs[i];
    float el[3], et[3], eh[3];
    DsHwAxes(b, el, et, eh);
    int got = 0;
    *skipped = 0;
    if (b->kind == DS_HW_WALL || b->kind == DS_HW_BACKSTOP || b->kind == DS_HW_COMMUNITY || b->kind == DS_HW_RAILING)
    {
        int thin_l = b->hl < b->ht; /* B2: across the thin axis */
        const float* across = thin_l ? el : et;
        const float* along = thin_l ? et : el;
        float half = thin_l ? b->hl : b->ht, len = thin_l ? b->ht : b->hl, zc = b->kind == DS_HW_RAILING ? b->cz : 1.0f;
        static const float f[3] = {0, 0.6f, -0.6f};
        for (int side = -1; side <= 1; side += 2)
        {
            int ok = 0;
            for (int k = 0; k < 3 && !ok; k++)
            {
                DsHwRay r = {{b->cx + across[0] * (half + 1.5f) * side + along[0] * len * f[k], b->cy + across[1] * (half + 1.5f) * side + along[1] * len * f[k], zc},
                    {-across[0] * side, -across[1] * side, 0}, 3.0f, 1.5f, (short)i, 0, (char)(side > 0)};
                if ((ok = DsHwRayTry(bs, n, xs, nx, i, &r))) out[got++] = r;
            }
            if (!ok) (*skipped)++;
        }
        return got;
    }
    if (b->kind == DS_HW_ROOF)
    {
        static const float f[5][2] = {{0, 0}, {0.6f, 0}, {-0.6f, 0}, {0, 0.6f}, {0, -0.6f}};
        for (int k = 0; k < 5; k++)
        {
            float x = b->cx + el[0] * b->hl * f[k][0] + et[0] * b->ht * f[k][1], y = b->cy + el[1] * b->hl * f[k][0] + et[1] * b->ht * f[k][1];
            float bottom = DsHwBottomZ(b, x, y);
            if (isnan(bottom) || bottom <= 2.0f + DS_HW_RAY_TOL) continue;
            DsHwRay r = {{x, y, 2.0f}, {0, 0, 1}, 10.0f, bottom - 2.0f, (short)i, 1, 0};
            if (DsHwRayTry(bs, n, xs, nx, i, &r)) { out[got++] = r; return got; }
        }
        (*skipped)++;
        return got;
    }
    float cp = cosf(b->pitch * 0.01745329f), ux = el[0] / cp, uy = el[1] / cp, run = b->hl * cp, tx = b->cx + b->hh * eh[0], ty = b->cy + b->hh * eh[1];
    if (b->kind == DS_HW_FLIGHT)
    {
        for (int s = 0; s < 3; s++)
        {
            float g = (s - 1) * 0.5f, x = tx + ux * run * g, y = ty + uy * run * g, top = DsHwTopZ(b, x, y);
            DsHwRay r = {{x, y, top + 1.5f}, {0, 0, -1}, 3.0f, 1.5f, (short)i, 2, (char)s};
            if (isnan(top) || top < DS_HW_FLOOR_TOL || !DsHwRayTry(bs, n, xs, nx, i, &r)) { *skipped = 3; return 0; }
            out[got++] = r;
        }
        return got;
    }
    static const float f[9][2] = {{0, 0}, {0, 0.6f}, {0, -0.6f}, {0.6f, 0}, {-0.6f, 0}, {0.6f, 0.6f}, {-0.6f, 0.6f}, {0.6f, -0.6f}, {-0.6f, -0.6f}};
    for (int k = 0; k < 9; k++)
    {
        float x = tx + ux * run * f[k][0] + et[0] * b->ht * f[k][1], y = ty + uy * run * f[k][0] + et[1] * b->ht * f[k][1], top = DsHwTopZ(b, x, y);
        if (isnan(top) || top < DS_HW_FLOOR_TOL) continue; /* flush with the floor: the floor would answer too */
        DsHwRay r = {{x, y, top + 1.5f}, {0, 0, -1}, 3.0f, 1.5f, (short)i, 2, 0};
        if (DsHwRayTry(bs, n, xs, nx, i, &r)) { out[got++] = r; return got; }
    }
    (*skipped)++;
    return got;
}

/* 0.2.151f (Tester B1): a lift's arrival pad. Disarmed, and its outside time set to -DS_HW_LIFT_HOLD: the timer had run
 * while the player was away, so a bare disarm re-armed on the next tick (DsPadStep) and the lift ping-ponged; and a
 * cleared timer alone re-arms 0.5 s later, before a slow teleport has landed. Now the pad stays disarmed until the player
 * has stood on it (DsPadStep zeroes the timer) and then been off it 0.5 s, or DS_HW_LIFT_HOLD s if the teleport never lands */
#define DS_HW_LIFT_HOLD 10.0f
static inline void DsHwLiftArrive(DsPadState* s)
{
    s->armed = 0;
    s->outside = -DS_HW_LIFT_HOLD;
    s->inside = 0;
}

#endif
