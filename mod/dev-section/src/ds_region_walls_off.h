/* ds_region_walls_off.h (0.3.0rl1c, the public release; the R&D lead / Main): the build WITHOUT ds_region_walls.h (the 88 region
 * wall pieces: Riggs dropped the regions in rg0). main.c includes this instead when DS_REGIONS is 0 (the default): no wall piece
 * (DS_RW_PIECES 0, the tables empty), the same functions (they loop over no piece), and the 8 regions' rows of our own octagon
 * layout (each region's centroid and entrance: rg0's read-back casts a ray 8 m inside the SE entrance). No game data here. */
#ifndef DS_REGION_WALLS_H
#define DS_REGION_WALLS_H
#include "ds_floor2k.h" /* DsF2kWall, DsF2kWallScale, DS_F2K_PANEL_HX */

#define DS_RW_PIECES 0
#define DS_RW_REGIONS 8
static const DsF2kWall kDsRwWalls[1] = {{0}};
static const unsigned char kDsRwRegion[1] = {0};
/* each region: its compass, the ring's centroid (the facing test's target) and its entrance centre */
typedef struct DsRwRegionRow { const char* compass; float in_x, in_y, gate_x, gate_y; } DsRwRegionRow;
static const DsRwRegionRow kDsRwRegions[DS_RW_REGIONS] = {
    {"N", -0.000f, 644.000f, 0.000f, 313.000f},
    {"NE", 455.377f, 455.377f, 221.324f, 221.324f},
    {"E", 644.000f, 0.000f, 313.000f, 0.000f},
    {"SE", 455.377f, -455.377f, 221.324f, -221.324f},
    {"S", 0.000f, -644.000f, 0.000f, -313.000f},
    {"SW", -455.377f, -455.377f, -221.324f, -221.324f},
    {"W", -644.000f, -0.000f, -313.000f, 0.000f},
    {"NW", -455.377f, 455.377f, -221.324f, 221.324f},
};

/* The panel (the border's wall_panel, 276.142 m long): scaled along x to the piece (len / 2 PANEL_HX), y / z 1, bottom at
 * the walk surface; local +y into the region. */
static inline float DsRwPanelScale(const DsF2kWall* w) { return w->len / (2.0f * DS_F2K_PANEL_HX); }
static inline void DsRwPanelPose(const DsF2kWall* w, float ox, float oy, float surface, float out[16])
{
    float r = w->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), sx = DsRwPanelScale(w);
    const float m[16] = {c * sx, s * sx, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, ox + w->cx, oy + w->cy, surface, 1};
    memcpy(out, m, sizeof m);
}

/* 1 when (x, y) is under a region wall's collider footprint grown by margin; *which = that piece */
static inline int DsRwUnder(float x, float y, float margin, int* which)
{
    for (int w = 0; w < DS_RW_PIECES; w++)
    {
        const DsF2kWall* p = &kDsRwWalls[w];
        float sc[3];
        DsF2kWallScale(p, sc);
        float r = p->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), dx = x - p->cx, dy = y - p->cy;
        float u = c * dx + s * dy, v = -s * dx + c * dy;
        if (fabsf(u) <= (DS_F2K_BOX_HX + DS_F2K_BOX_R) * sc[0] + margin && fabsf(v) <= (DS_F2K_BOX_HY + DS_F2K_BOX_R) * sc[1] + margin)
        {
            if (which) *which = w;
            return 1;
        }
    }
    return 0;
}

/* A floor ray point under a region wall: pushed out across that wall (to the side it is on) until it keeps margin from every
 * region wall; at most 4 pushes (a ring corner). 1 = clear (moved or not), 0 = still under one (the caller skips that ray). */
static inline int DsRwClear(float* x, float* y, float margin, int* moved)
{
    int w = -1;
    for (int t = 0; t < 4 && DsRwUnder(*x, *y, margin, &w); t++)
    {
        const DsF2kWall* p = &kDsRwWalls[w];
        float sc[3];
        DsF2kWallScale(p, sc);
        float r = p->yaw * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), dx = *x - p->cx, dy = *y - p->cy;
        float v = -s * dx + c * dy, out = (DS_F2K_BOX_HY + DS_F2K_BOX_R) * sc[1] + margin + 0.01f, to = v < 0 ? -out : out;
        *x += -s * (to - v);
        *y += c * (to - v);
        (*moved)++;
    }
    return !DsRwUnder(*x, *y, margin, NULL);
}

/* A region wall piece's 4 read-back rays (from the surface + 35 m, 40 m down), in its frame (along, inward), and what each
 * must hit, m above the surface: its top at the centre and 0.8 m either side (+30), the road / floor 1.3 m outside its outer
 * face (0). The region side is not cast: the region's terrain lies there at its own height. */
#define DS_RW_RAYS 4
#define DS_RW_ROAD_TOL 0.15f /* m: the road-side ray (a stamp box reaches the road at +0.05 m, test_rw_cross; the wall top is 30 m) */
static inline void DsRwRays(float uv[DS_RW_RAYS][2], float want[DS_RW_RAYS])
{
    const float a[DS_RW_RAYS][2] = {{0, 0}, {0, 0.8f}, {0, -0.8f}, {0, -2.3f}};
    const float b[DS_RW_RAYS] = {DS_F2K_WALL_HEIGHT, DS_F2K_WALL_HEIGHT, DS_F2K_WALL_HEIGHT, 0.0f};
    memcpy(uv, a, sizeof a);
    memcpy(want, b, sizeof b);
}

#endif
