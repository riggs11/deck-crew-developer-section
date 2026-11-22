/* ds_floor2k.h (Backend, 0.2.138 floor2k): the 2 km floor's pure parts, tested offline (tests/test_ds_floor2k.c).
 * - the collision pieces (ds_floor2k_table.h, generated from the Designer's layout.json): scaled section boxes, sz = 1,
 *   a hole exactly the platform's size, a shape mask; DS_F2K_SHAPE picks the shape (1 square, 2 octagon);
 * - each piece's spawn pose (yaw and scale in the axis rows, origin PLAT_TOP below the walk surface: top flush);
 * - its points in its own frame (the read-back rays at its centre and corners);
 * - 0.2.140: the octagon's border wall (kDsF2kWalls): 24 collider boxes, 2 m thick, 30 m above the floor and 1 m sunk,
 *   the outer face on the border, 0.5 m overlaps, and one no-physics panel per piece, the Designer's wall_panel (WALL.md numbers,
 *   LIVE-proven by the 0.2.139 probe: axis lengths kept at yaw 45, top +30.000, faces at 0.8 / 1.3 m, the walk-in stopped);
 * - the ground quads (no physics) on an 8 x 8 grid of 250 m covering the square; for the octagon (0.2.139) only the 40
 *   fully inside it, plus the corner unit 4 times (yaw 0 / 90 / 180 / 270) covering the cut quads' area to the diagonal;
 * - the guard: nothing of ours placed or teleported more than DS_F2K_GUARD (1800 m) across from the platform centre, nor
 *   more than DS_F2K_GUARD3D (1900 m) from the world origin in 3D (LIVE 0.2.137: the Helldiver is removed for good past
 *   world x 1900..1950; Code Research floor2k-facts A6, GUESS: a ~2000 m sphere around the world origin - alive at 1970,
 *   removed at 2018 in 3D).
 * No game calls here; main.c (F2K*) spawns, reads back and logs. */
#ifndef DS_FLOOR2K_H
#define DS_FLOOR2K_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ds_floor2k_table.h"

#ifndef DS_F2K_SHAPE
#define DS_F2K_SHAPE 2              /* 1 = objective 1's square, 2 = objective 2's octagon (one define; 0.2.139: octagon) */
#endif
#define DS_F2K_SEC_W 19.926f        /* the section box at scale 1 (PLAT_DX, PLAT_DY) */
#define DS_F2K_SEC_H 15.94f
#define DS_F2K_TOP 1.015f           /* the box's walk top above its origin (PLAT_TOP; sz = 1 keeps it) */
#define DS_F2K_GROUND_N 8           /* ground quads per side */
#define DS_F2K_GROUND_SIZE 250.0f   /* m, the quad unit's size (unscaled) */
#define DS_F2K_GROUND_DOWN 0.03f    /* the quads' top below the walk surface: the platform and the deck render above */
#define DS_F2K_GROUND_COUNT (DS_F2K_GROUND_N * DS_F2K_GROUND_N)
#define DS_F2K_GUARD 1800.0f        /* m: horizontally from the platform centre */
#define DS_F2K_GUARD3D 1900.0f      /* m: in 3D from the world origin (the bound's sphere is about 2000 m) */
enum { DS_F2K_IN = 0, DS_F2K_OUT_FLAT = 1, DS_F2K_OUT_SPHERE = 2 };
#define DS_F2K_RAY_INSET 1.0f       /* m: the corner rays this far inside a piece */

/* 1 when row `i` belongs to the chosen shape. */
static inline int DsF2kInShape(int i) { return (kDsF2kPieces[i].shape & DS_F2K_SHAPE) != 0; }

/* The piece's scale (sz = 1). */
static inline void DsF2kScale(const DsF2kPiece* p, float s[3])
{
    s[0] = p->w / DS_F2K_SEC_W;
    s[1] = p->h / DS_F2K_SEC_H;
    s[2] = 1.0f;
}

/* (u, v) in the piece's own frame (m from its centre, along its local x / y) -> m from the platform centre. */
static inline void DsF2kPoint(const DsF2kPiece* p, float u, float v, float* x, float* y)
{
    float r = p->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r);
    *x = p->cx + c * u - s * v;
    *y = p->cy + s * u + c * v;
}

/* 1 when (x, y), m from the platform centre, lies in the piece grown by `eps` (negative: shrunk). */
static inline int DsF2kInPiece(const DsF2kPiece* p, float x, float y, float eps)
{
    float r = p->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), dx = x - p->cx, dy = y - p->cy;
    float u = c * dx + s * dy, v = -s * dx + c * dy;
    return fabsf(u) <= p->w * 0.5f + eps && fabsf(v) <= p->h * 0.5f + eps;
}

/* The piece's spawn pose in the world: the platform centre (ox, oy), the walk surface z. Rows x, y, z axes (scaled),
 * then the position; the origin DS_F2K_TOP below the surface, so the top is flush (LIVE 0.2.137, dz -1.015 at sz 1). */
static inline void DsF2kPose(const DsF2kPiece* p, float ox, float oy, float surface, float out[16])
{
    float r = p->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), sc[3];
    DsF2kScale(p, sc);
    const float m[16] = {c * sc[0], s * sc[0], 0, 0, -s * sc[1], c * sc[1], 0, 0, 0, 0, sc[2], 0, ox + p->cx, oy + p->cy,
        surface - DS_F2K_TOP, 1};
    memcpy(out, m, sizeof m);
}

/* The 5 read-back points of a piece: its centre, then its corners DS_F2K_RAY_INSET inside (m from the platform centre). */
static inline void DsF2kRayPoints(const DsF2kPiece* p, float pts[5][2])
{
    float hu = p->w * 0.5f - DS_F2K_RAY_INSET, hv = p->h * 0.5f - DS_F2K_RAY_INSET;
    const float uv[5][2] = {{0, 0}, {-hu, -hv}, {hu, -hv}, {hu, hv}, {-hu, hv}};
    for (int k = 0; k < 5; k++) DsF2kPoint(p, uv[k][0], uv[k][1], &pts[k][0], &pts[k][1]);
}

/* Ground quad k (0..DS_F2K_GROUND_COUNT-1): its centre, m from the platform centre. Row-major along +x. */
static inline void DsF2kGroundAt(int k, float* x, float* y)
{
    float first = -(DS_F2K_GROUND_N - 1) * DS_F2K_GROUND_SIZE * 0.5f;
    *x = first + (float)(k % DS_F2K_GROUND_N) * DS_F2K_GROUND_SIZE;
    *y = first + (float)(k / DS_F2K_GROUND_N) * DS_F2K_GROUND_SIZE;
}

/* The octagon (objective 2), from the table's apothem and half side: 1 inside (grown by eps). */
static inline int DsF2kInOctagon(float x, float y, float eps)
{
    float a = DS_F2K_APOTHEM + eps;
    return fabsf(x) <= a && fabsf(y) <= a && fabsf(x) + fabsf(y) <= DS_F2K_APOTHEM + DS_F2K_SIDE_HALF + eps * 1.41421356f;
}

/* The guard on a world point (wx, wy, wz), the platform centre (cx, cy; pass the point itself when no room is up):
 * DS_F2K_IN, or which limit it is past - DS_F2K_OUT_FLAT (more than DS_F2K_GUARD across from the centre; also nan / inf)
 * or DS_F2K_OUT_SPHERE (more than DS_F2K_GUARD3D from the world origin in 3D). *r = across from the centre, *d3 = 3D from
 * the origin (either may be NULL). */
static inline int DsF2kGuard(float wx, float wy, float wz, float cx, float cy, float* r, float* d3)
{
    float dc = sqrtf((wx - cx) * (wx - cx) + (wy - cy) * (wy - cy)), dw = sqrtf(wx * wx + wy * wy + wz * wz);
    if (r) *r = dc;
    if (d3) *d3 = dw;
    if (!isfinite(dc) || !isfinite(dw) || dc > DS_F2K_GUARD) return DS_F2K_OUT_FLAT;
    return dw > DS_F2K_GUARD3D ? DS_F2K_OUT_SPHERE : DS_F2K_IN;
}

/* The guard on a footprint: a rectangle centred at world (wx, wy), half sizes hw / hh along its own axes, turned `yaw`
 * degrees, at height wz. DS_F2K_IN when all 4 corners pass, else the first failing corner's result (its values in *r,
 * *d3; it in at[2] when not NULL). */
static inline int DsF2kGuardBox(float wx, float wy, float wz, float hw, float hh, float yaw, float cx, float cy, float* r, float* d3,
    float at[2])
{
    float a = yaw * 3.14159265f / 180.0f, c = cosf(a), s = sinf(a);
    for (int k = 0; k < 4; k++)
    {
        float u = k & 1 ? hw : -hw, v = k & 2 ? hh : -hh, x = wx + c * u - s * v, y = wy + s * u + c * v;
        int g = DsF2kGuard(x, y, wz, cx, cy, r, d3);
        if (at) { at[0] = x; at[1] = y; }
        if (g) return g;
    }
    return DsF2kGuard(wx, wy, wz, cx, cy, r, d3); /* the centre's values when all pass */
}

/* ---- 0.2.139 the octagon's ground: the quads kept and the corner unit ------------------------------------------ */
#define DS_F2K_GROUND_MASK (DS_F2K_SHAPE == 2 ? DS_F2K_GROUND_MASK_OCTAGON : DS_F2K_GROUND_MASK_SQUARE)
#define DS_F2K_CORNERS (DS_F2K_SHAPE == 2 ? 4 : 0)

/* 1 when ground quad k is spawned for the chosen shape. */
static inline int DsF2kGroundKept(int k) { return (int)((DS_F2K_GROUND_MASK >> k) & 1u); }

/* Corner unit c (0..3): its origin (m from the platform centre) and yaw (degrees): R(90 c) (CORNER_OX, CORNER_OY). */
static inline void DsF2kCornerAt(int c, float* x, float* y, float* yaw)
{
    static const float k[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}}; /* cos, sin of 0 / 90 / 180 / 270 */
    *x = k[c][0] * DS_F2K_CORNER_OX - k[c][1] * DS_F2K_CORNER_OY;
    *y = k[c][1] * DS_F2K_CORNER_OX + k[c][0] * DS_F2K_CORNER_OY;
    *yaw = 90.0f * (float)c;
}

/* 1 when (lx, ly), in the corner unit's own frame, lies in cell i (convex, counter-clockwise), grown by eps. */
static inline int DsF2kCellHas(int i, float lx, float ly, float eps)
{
    const DsF2kCell* c = &kDsF2kCorner[i];
    for (int a = 0; a < c->n; a++)
    {
        const float* p = c->v[a];
        const float* q = c->v[(a + 1) % c->n];
        float ex = q[0] - p[0], ey = q[1] - p[1], len = sqrtf(ex * ex + ey * ey);
        if (len < 1e-6f) continue;
        if ((ex * (ly - p[1]) - ey * (lx - p[0])) / len < -eps) return 0; /* right of a counter-clockwise edge: outside */
    }
    return 1;
}

/* How many ground pieces (kept quads and corner-unit cells) hold the point (x, y), m from the platform centre, grown by eps. */
static inline int DsF2kGroundCount(float x, float y, float eps)
{
    int n = 0;
    for (int k = 0; k < DS_F2K_GROUND_COUNT; k++)
    {
        if (!DsF2kGroundKept(k)) continue;
        float cx, cy;
        DsF2kGroundAt(k, &cx, &cy);
        n += fabsf(x - cx) <= DS_F2K_GROUND_SIZE * 0.5f + eps && fabsf(y - cy) <= DS_F2K_GROUND_SIZE * 0.5f + eps;
    }
    for (int c = 0; c < DS_F2K_CORNERS; c++)
    {
        float ox, oy, yaw;
        DsF2kCornerAt(c, &ox, &oy, &yaw);
        float r = -yaw * 3.14159265f / 180.0f, cs = cosf(r), sn = sinf(r), dx = x - ox, dy = y - oy;
        float lx = cs * dx - sn * dy, ly = sn * dx + cs * dy; /* into the unit's frame */
        for (int i = 0; i < DS_F2K_CORNER_CELLS; i++) n += DsF2kCellHas(i, lx, ly, eps);
    }
    return n;
}

/* The room's own target (RM.target: the teleports, the MoveObject detour, the parts): 1 when it passes the guard as a
 * point (its own centre: only the 3D sphere can refuse it). */
static inline int DsF2kTargetOk(const float t[3])
{
    return DsF2kGuard(t[0], t[1], t[2], t[0], t[1], 0, 0) == DS_F2K_IN;
}

/* ---- 0.2.140 the border wall --------------------------------------------------------------------------------- */
#define DS_F2K_WALLS (DS_F2K_SHAPE == 2 ? DS_F2K_WALL_ROWS : 0)
#define DS_F2K_WALL_THICK 2.0f      /* m */
#define DS_F2K_WALL_HEIGHT 30.0f    /* m above the walk surface */
#define DS_F2K_WALL_SINK 1.0f       /* m into the floor: the foot is sealed whatever the convex radius does */
#define DS_F2K_WALL_OVERLAP 0.5f    /* m past each end: neighbours and corners close */
/* the panel (riggs/dev_section/floor/wall_panel, the Designer's mesh): a closed 2 m box, local x +-PANEL_HX, y +-1 (+y
 * inward, the inner face at y +1), z 0..30, origin at its footprint centre at floor level - the collision piece's own
 * footprint, so it spawns at the piece's x, y and yaw, scale 1, at the walk surface */
#define DS_F2K_PANEL_HX 138.071f    /* the core third of a side (828.427 / 3 / 2): no end overlap */
#define DS_F2K_PANEL_HY 1.0f
#define DS_F2K_PANEL_H 30.0f
/* the section box's core and surface half sizes (its convex radius 0.015): DATA (0.2.137 / 0.2.139) the surface scales */
#define DS_F2K_BOX_HX 9.963f
#define DS_F2K_BOX_HY 7.97f
#define DS_F2K_BOX_HZ 1.0f
#define DS_F2K_BOX_R 0.015f

/* The wall piece's scale: the length (+ the overlap at each end) on the core, the thickness and height on the surface. */
static inline void DsF2kWallScale(const DsF2kWall* w, float s[3])
{
    s[0] = (w->len * 0.5f + DS_F2K_WALL_OVERLAP) / DS_F2K_BOX_HX;
    s[1] = DS_F2K_WALL_THICK * 0.5f / (DS_F2K_BOX_HY + DS_F2K_BOX_R);
    s[2] = (DS_F2K_WALL_HEIGHT + DS_F2K_WALL_SINK) * 0.5f / (DS_F2K_BOX_HZ + DS_F2K_BOX_R);
}

/* Its centre's height above the walk surface: the box from -SINK to +HEIGHT. */
#define DS_F2K_WALL_ZC ((DS_F2K_WALL_HEIGHT - DS_F2K_WALL_SINK) * 0.5f)

/* The wall piece's spawn pose: R(yaw) diag(s), centre 1 m inside the border, DS_F2K_WALL_ZC above the surface. */
static inline void DsF2kWallPose(const DsF2kWall* w, float ox, float oy, float surface, float out[16])
{
    float r = w->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), sc[3];
    DsF2kWallScale(w, sc);
    const float m[16] = {c * sc[0], s * sc[0], 0, 0, -s * sc[1], c * sc[1], 0, 0, 0, 0, sc[2], 0, ox + w->cx, oy + w->cy,
        surface + DS_F2K_WALL_ZC, 1};
    memcpy(out, m, sizeof m);
}

/* (u, v) in the wall's own frame (along, inward) -> m from the platform centre. */
static inline void DsF2kWallPoint(const DsF2kWall* w, float u, float v, float* x, float* y)
{
    float r = w->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r);
    *x = w->cx + c * u - s * v;
    *y = w->cy + s * u + c * v;
}

/* 1 when the point (x, y, h m above the walk surface) is inside the wall piece's box. core 1: the box without its
 * convex radius (the smaller case, if the radius did not scale); 0: its surface (the measured case). */
static inline int DsF2kWallHas(const DsF2kWall* w, float x, float y, float h, int core)
{
    float sc[3];
    DsF2kWallScale(w, sc);
    float rad = core ? 0.0f : DS_F2K_BOX_R;
    float r = w->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), dx = x - w->cx, dy = y - w->cy;
    float u = c * dx + s * dy, v = -s * dx + c * dy;
    return fabsf(u) <= (DS_F2K_BOX_HX + rad) * sc[0] && fabsf(v) <= (DS_F2K_BOX_HY + rad) * sc[1]
        && fabsf(h - DS_F2K_WALL_ZC) <= (DS_F2K_BOX_HZ + rad) * sc[2];
}

/* The panel's spawn pose: its OWN pose, not the collision's matrix (Modeler) - the piece's x, y and yaw, scale 1, its
 * bottom at the walk surface. */
static inline void DsF2kPanelPose(const DsF2kWall* w, float ox, float oy, float surface, float out[16])
{
    float r = w->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r);
    const float m[16] = {c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, ox + w->cx, oy + w->cy, surface, 1};
    memcpy(out, m, sizeof m);
}

/* 1 when the point (x, y, h m above the surface) is inside the panel box of piece w (grown by eps). */
static inline int DsF2kPanelHas(const DsF2kWall* w, float x, float y, float h, float eps)
{
    float r = w->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), dx = x - w->cx, dy = y - w->cy;
    float u = c * dx + s * dy, v = -s * dx + c * dy;
    return fabsf(u) <= DS_F2K_PANEL_HX + eps && fabsf(v) <= DS_F2K_PANEL_HY + eps && h >= -eps && h <= DS_F2K_PANEL_H + eps;
}

/* The facing test (Modeler): the panel's local +y row (cos(yaw + 90), sin(yaw + 90)) dotted with the unit direction from
 * its centre (x, y) to the platform centre (0, 0); > 0 = its inner face looks inward. main.c reads the row back live. */
static inline float DsF2kFacing(float yx, float yy, float x, float y)
{
    float l = sqrtf(x * x + y * y), ly = sqrtf(yx * yx + yy * yy);
    return l > 0 && ly > 0 ? (yx * -x + yy * -y) / (l * ly) : 0;
}

/* The 5 read-back rays of a wall piece, in its frame: (along, inward) and what each must hit, m above the surface
 * (DS_F2K_WALL_NONE: nothing). Top at the centre and 0.8 m either side of it; 1.3 m inside the inner face (the floor);
 * 1.3 m outside the outer face (past the border: nothing). */
#define DS_F2K_WALL_NONE (-1000.0f)
static inline void DsF2kWallRays(float uv[5][2], float want[5])
{
    const float a[5][2] = {{0, 0}, {0, 0.8f}, {0, -0.8f}, {0, 1.3f}, {0, -1.3f}};
    const float b[5] = {DS_F2K_WALL_HEIGHT, DS_F2K_WALL_HEIGHT, DS_F2K_WALL_HEIGHT, 0.0f, DS_F2K_WALL_NONE};
    memcpy(uv, a, sizeof a);
    memcpy(want, b, sizeof b);
}

/* ---- 0.2.141 the floor's rays and the wall ----------------------------------------------------------------------
 * 0.2.140 LIVE: "232 of 280 rays at the walk surface (worst 2.000 m) -> FAIL" - the 24 edge floor pieces' two outer
 * corner rays (1 m inside the piece, so 1 m inside the border) start inside the wall and hit its top. The floor is fine. */
#define DS_F2K_RAY_WALL_CLEAR 0.5f /* m a floor ray keeps from any wall piece */

/* 1 when (x, y) lies under a wall piece's footprint (its surface size) grown by margin. */
static inline int DsF2kUnderWall(float x, float y, float margin)
{
    for (int w = 0; w < DS_F2K_WALLS; w++)
    {
        const DsF2kWall* p = &kDsF2kWalls[w];
        float sc[3];
        DsF2kWallScale(p, sc);
        float r = p->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), dx = x - p->cx, dy = y - p->cy;
        float u = c * dx + s * dy, v = -s * dx + c * dy;
        if (fabsf(u) <= (DS_F2K_BOX_HX + DS_F2K_BOX_R) * sc[0] + margin && fabsf(v) <= (DS_F2K_BOX_HY + DS_F2K_BOX_R) * sc[1] + margin)
            return 1;
    }
    return 0;
}

/* The floor piece's 5 read-back points (DsF2kRayPoints), each one that lies under the wall moved toward the piece's
 * centre, 0.5 m at a time, until it keeps DS_F2K_RAY_WALL_CLEAR from every wall piece: it still checks the floor next to
 * the wall, inside its inner face. *moved = how many were moved (none can be left under a wall: the centre is far inside). */
static inline void DsF2kRayPointsClear(const DsF2kPiece* p, float pts[5][2], int* moved)
{
    DsF2kRayPoints(p, pts);
    *moved = 0;
    for (int k = 0; k < 5; k++)
    {
        if (!DsF2kUnderWall(pts[k][0], pts[k][1], DS_F2K_RAY_WALL_CLEAR)) continue;
        (*moved)++;
        float dx = p->cx - pts[k][0], dy = p->cy - pts[k][1], len = sqrtf(dx * dx + dy * dy);
        for (float step = 0.5f; step < len && DsF2kUnderWall(pts[k][0], pts[k][1], DS_F2K_RAY_WALL_CLEAR); step = 0.5f)
        {
            pts[k][0] += dx / len * step;
            pts[k][1] += dy / len * step;
            dx = p->cx - pts[k][0];
            dy = p->cy - pts[k][1];
            len = sqrtf(dx * dx + dy * dy);
        }
    }
}

/* 0.2.141 (N1, Tester): the summary's "missing" text. walls = the wall pieces this shape wants (0: none, ""); refused =
 * the spawn refused the whole wall (no collider or panel); tried / panel_have / wall_have = bit w per piece. "" when
 * nothing is missing; "the wall (all N pieces: not spawned)" when refused or nothing was tried; else "panel 3, wall 12"
 * (a missing panel means its piece has no collision either), cut with "... (+N more)" when it does not fit. Returns the
 * count missing. */
static inline int DsF2kWallMissingText(int walls, int refused, uint32_t tried, uint32_t panel_have, uint32_t wall_have, char* out,
    size_t size)
{
    out[0] = 0;
    if (walls <= 0 || size < 48) return 0;
    if (refused || !tried)
    {
        snprintf(out, size, "the wall (all %d pieces: not spawned)", walls);
        return walls;
    }
    int n = 0, shown = 0;
    size_t at = 0;
    for (int w = 0; w < walls; w++)
    {
        if (!(tried >> w & 1u)) { n++; continue; } /* never asked for: missing too */
        int panel = !(panel_have >> w & 1u), wall = !panel && !(wall_have >> w & 1u);
        if (!panel && !wall) continue;
        n++;
        char one[24];
        int len = snprintf(one, sizeof one, "%s%s %d", shown ? ", " : "", panel ? "panel" : "wall", w);
        if (at + (size_t)len + 24 < size) /* room left for " ... (+NN more)" */
        {
            memcpy(out + at, one, (size_t)len + 1);
            at += (size_t)len;
            shown++;
        }
    }
    if (n > shown) snprintf(out + at, size - at, "%s... (+%d more)", shown ? ", " : "", n - shown);
    return n;
}

#endif
