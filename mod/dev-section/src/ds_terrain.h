/* ds_terrain.h (Backend, 0.2.145; Riggs: "i don't care if its safe or risky as long as it gets the job done"): the pure
 * parts of `terrain build [z] [nav]` / `terrain free` / `terrain status` - the whole terrain chain on the ship from Code
 * Research's terrain-chain.md (VERIFIED / GUESS as it marks them): the steps, the line, the packages, the stamp terrain
 * units, the terrain_generator_* viewports in order, the runtime terrain's arguments, the ray span (tests/test_ds_terrain.c).
 * No game calls here. */
#ifndef DS_TERRAIN_H
#define DS_TERRAIN_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the steps, in terrain-chain.md's order */
enum
{
    DS_TB_IDLE,
    DS_TB_PACKAGES,  /* 1: pkg each, wait for PackageHasLoaded (90 s, then on with what loaded) */
    DS_TB_STAMPS,    /* 2: the stamp terrain units (WorldSpawnUnit), node 0 read back */
    DS_TB_MATERIALS, /* 3: the merge materials' binds - SKIPPED on run 1 (instance pointers not mapped; flattening only) */
    DS_TB_VIEWPORTS, /* 4: the 7 terrain_generator_* viewports, each 3 frames, in order */
    DS_TB_LOOKUNIT,  /* 4b (0.2.149): World +0x188 = exe 0x336570(world, desc[6]) -> the terrain's look unit */
    DS_TB_CREATE,    /* 5.1: World +0x198 = exe 0x336700 -> the runtime terrain */
    DS_TB_POLL,      /* 5.1b (0.2.147): World +0x1A0's two done flags [[t+0x30]+0x50 / +0x51], up to 10 s */
    DS_TB_PHYSICS,   /* 5.2: World +0x1A8 -> exe 0x1AC210, 3 frames after the create */
    DS_TB_REGISTER,  /* 5.3: World +0x1B0 -> exe 0x1AC780 */
    DS_TB_NAVMESH,   /* 5.4: World +0x1B8 -> exe 0x1ADC20 - only with `nav` (optional on run 1) */
    DS_TB_UPLOAD,    /* 5.5 (0.2.149): World +0x1E8 = exe 0x336B00, then the 3 layer globals (App +0x158 / +0x208) */
    DS_TB_READBACK,  /* rays (the shape id), the terrain record, tcap */
    DS_TB_DONE,
    DS_TB_STEPS
};

static inline const char* DsTbStepName(int step)
{
    static const char* name[DS_TB_STEPS] = {"idle", "packages", "stamps", "materials", "viewports", "look unit", "create", "poll", "physics", "register",
        "navmesh", "upload", "read-back", "done"};
    return step >= 0 && step < DS_TB_STEPS && name[step] ? name[step] : "?";
}

/* the runtime terrain's pose z (GUESS, Code Research: the game uses -500 round the world origin; +20 puts a mid surface
 * near our room's floor, about 520): `terrain build [z]` sets it, within +-2000 */
#define DS_TB_POSE_Z 20.0f
#define DS_TB_POSE_Z_MAX 2000.0f

/* 0.2.146: build's options (any order after the z): nav, nostamps / stampsonly (one of them), nolook */
/* 0.2.147: mat <hash>, size <m> (the FULL size), zr <z0> <z1> */
/* 0.2.149: lu <id>[,<id>...] (the look unit's 6 resource ids; `lu 0` none), timeoutphys (physics even after a poll timeout) */
typedef struct DsTbOpts { float z; int nav, nostamps, stampsonly, nolook, timeoutphys; uint64_t material; float size, zr0, zr1; uint64_t desc[6]; } DsTbOpts;
/* 0.2.149 the look units (the Compiler, swamp-look-units.md): unit 0 = a 30-layer base look unit (GUESS which one; its
 * projector_NN slots get units 1-5's materials), unit 1 = the swamp's own look unit (9 layers, in 2f592487ac8c57a5) */
static const struct { uint64_t unit, package; const char* name; } kDsTbLookUnits[] = {
    {0xA4471002723A2DC7ull, 0x584313598FD10B3Aull, "a 30-layer base look unit (GUESS unit 0)"},
    {0x920C9D9AB2D62911ull, 0xBC96D2630859E076ull, "the other 30-layer base look unit"},
    {0x192DDE62A8613187ull, 0x2F592487AC8C57A5ull, "the swamp's look unit (9 layers)"},
};
#define DS_TB_LOOK_UNITS_N (sizeof kDsTbLookUnits / sizeof kDsTbLookUnits[0])
static const uint64_t kDsTbDesc[6] = {0xA4471002723A2DC7ull, 0x192DDE62A8613187ull, 0, 0, 0, 0};
#define DS_TB_LU_WAIT 30.0f /* s: unit 0 of the look unit must be in the engine (its package loads) */
/* the package of a known look unit, else 0 */
static inline uint64_t DsTbLookUnitPackage(uint64_t unit)
{
    for (size_t k = 0; unit && k < DS_TB_LOOK_UNITS_N; k++)
        if (kDsTbLookUnits[k].unit == unit) return kDsTbLookUnits[k].package;
    return 0;
}
/* "a,b,..." (1..6 hex ids, "0" allowed after the first; a lone "0" = no look unit) -> desc; the count, 0 bad */
static inline int DsTbParseLu(const char* s, uint64_t desc[6])
{
    uint64_t d[6] = {0};
    int n = 0;
    while (*s)
    {
        const char* e = strchr(s, ',');
        size_t len = e ? (size_t)(e - s) : strlen(s);
        char h[24];
        if (n >= 6 || !len || len > 18) return 0;
        memcpy(h, s, len);
        h[len] = 0;
        const char* p = (h[0] == '0' && (h[1] == 'x' || h[1] == 'X')) ? h + 2 : h;
        if (!*p || strlen(p) > 16 || strspn(p, "0123456789abcdefABCDEF") != strlen(p)) return 0;
        d[n++] = strtoull(p, NULL, 16);
        s += len;
        if (*s == ',') { s++; if (!*s) return 0; }
    }
    if (!n || (!d[0] && n > 1)) return 0; /* unit 0 first (0x1AA550 derefs it); 0 alone = none */
    memcpy(desc, d, sizeof d);
    return n;
}
/* 0.2.149 `terrain heights`: a world (x, y) -> the CPU heights' (column, row) and index (row * w + column). GUESS orientation
 * (the body is translated by (-size/2, +size/2): column 0 at x -size/2, row 0 at y +size/2); 0 outside */
static inline int DsTbHeightIndex(float x, float y, float size, uint32_t w, uint32_t h, uint32_t* col, uint32_t* row, uint64_t* index)
{
    if (!(size > 0) || w < 2 || h < 2 || w > 16384 || h > 16384) return 0;
    float u = (x + size * 0.5f) / size, v = (size * 0.5f - y) / size;
    if (!(u >= 0 && u <= 1 && v >= 0 && v <= 1)) return 0;
    *col = (uint32_t)(u * (float)(w - 1) + 0.5f);
    *row = (uint32_t)(v * (float)(h - 1) + 0.5f);
    *index = (uint64_t)*row * w + *col;
    return 1;
}
#define DS_TB_SIZE 4095.5f     /* 0.2.147: the create's size is the FULL size (map_size - 0.5, 0.5 m cells): +-2047.75 */
#define DS_TB_SIZE_MAX 8191.5f
#define DS_TB_ZR_MAX 5000.0f   /* |z0|, |z1| */
#define DS_TB_POLL_WAIT 10.0f  /* s: the done flags' wait */
#define DS_TB_HIDE_Z -900.0f   /* nostamps: the create's one stamp, world z, under the floor */
/* a finite number word within +-lim */
static inline int DsTbNum(const char* s, float lim, float* v)
{
    char* e = NULL;
    *v = strtof(s, &e);
    return *s && e && !*e && isfinite(*v) && fabsf(*v) <= lim;
}
/* the body's world z for a raw u16 height (VERIFIED 0x7868D0: offset -0.5 (z1 - z0), the pose ignored) */
static inline float DsTbBodyZ(uint32_t raw, float zr0, float zr1)
{
    return ((float)raw / 65535.0f - 0.5f) * (zr1 - zr0);
}
static inline int DsTbParseOpts(const char* args, DsTbOpts* o, const char** why)
{
    char w[14][120]; /* 0.2.149: an lu list is up to 6 x 18 + 5 characters */
    int n = sscanf(args, "%119s %119s %119s %119s %119s %119s %119s %119s %119s %119s %119s %119s %119s %119s", w[0], w[1], w[2], w[3], w[4], w[5], w[6],
        w[7], w[8], w[9], w[10], w[11], w[12], w[13]);
    memset(o, 0, sizeof *o);
    o->z = DS_TB_POSE_Z;
    o->material = 0xF83B2698E4B13C7Dull; /* DS_TB_MATERIAL, defined below */
    o->size = DS_TB_SIZE;
    o->zr0 = 0.0f; /* DS_TB_ZMIN / DS_TB_ZMAX, defined below */
    o->zr1 = 1000.0f;
    memcpy(o->desc, kDsTbDesc, sizeof o->desc); /* 0.2.149: the look unit's default */
    *why = "terrain build [z] [nav] [nostamps | stampsonly] [nolook] [mat <hash>] [size <m>] [zr <z0> <z1>] [lu <id,...>] [timeoutphys] | free | status | rays "
        "| shape | mat | look <hash> | globals | heights";
    if (n < 1 || strcmp(w[0], "build") || n > 14) return 0;
    int had_mat = 0, had_size = 0, had_zr = 0, had_lu = 0;
    for (int i = 1; i < n; i++)
    {
        if (!strcmp(w[i], "lu")) /* 0.2.149 */
        {
            *why = "lu needs 1..6 hex unit ids, comma-separated, unit 0 first (lu 0 = no look unit)";
            if (had_lu || i + 1 >= n || !DsTbParseLu(w[i + 1], o->desc)) return 0;
            had_lu = 1;
            i++;
            continue;
        }
        if (!strcmp(w[i], "size")) /* 0.2.147 */
        {
            *why = "size needs the full size in m, within 1 .. 8191.5";
            if (had_size || i + 1 >= n || !DsTbNum(w[i + 1], DS_TB_SIZE_MAX, &o->size) || o->size < 1.0f) return 0;
            had_size = 1;
            i++;
            continue;
        }
        if (!strcmp(w[i], "zr")) /* 0.2.147 */
        {
            *why = "zr needs <z0> <z1>, z0 < z1, each within +-5000";
            if (had_zr || i + 2 >= n || !DsTbNum(w[i + 1], DS_TB_ZR_MAX, &o->zr0) || !DsTbNum(w[i + 2], DS_TB_ZR_MAX, &o->zr1) || !(o->zr0 < o->zr1))
                return 0;
            had_zr = 1;
            i += 2;
            continue;
        }
        if (!strcmp(w[i], "mat")) /* 0.2.147: mat <hash> */
        {
            char* e = NULL;
            const char* h = i + 1 < n ? w[i + 1] : "";
            if (h[0] == '0' && (h[1] == 'x' || h[1] == 'X')) h += 2;
            uint64_t m = *h && strspn(h, "0123456789abcdefABCDEF") == strlen(h) ? strtoull(h, &e, 16) : 0; /* B2: hex digits only, no sign */
            *why = "mat needs a material hash (hex)";
            if (had_mat || !m || !e || *e || strlen(h) > 16) return 0;
            o->material = m;
            had_mat = 1;
            i++;
            continue;
        }
        int* flag = !strcmp(w[i], "nav") ? &o->nav : !strcmp(w[i], "nostamps") ? &o->nostamps : !strcmp(w[i], "stampsonly") ? &o->stampsonly
            : !strcmp(w[i], "nolook") ? &o->nolook : !strcmp(w[i], "timeoutphys") ? &o->timeoutphys : NULL;
        if (flag) { if (*flag) return 0; *flag = 1; continue; }
        if (i != 1) return 0; /* the z first */
        char* end = NULL;
        float v = strtof(w[i], &end);
        *why = "the pose z must be a number within +-2000";
        if (!*w[i] || *end || !isfinite(v) || fabsf(v) > DS_TB_POSE_Z_MAX) return 0;
        o->z = v;
    }
    *why = "nostamps and stampsonly together";
    if (o->nostamps && o->stampsonly) return 0;
    *why = "";
    return 1;
}

/* "build [z] [nav]" 1 (*z, *nav), "free" 2, "status" 3; 0 bad (and *why) */
static inline int DsTbParse(const char* args, float* z, int* nav, const char** why)
{
    char w[4][24];
    int n = sscanf(args, "%23s %23s %23s %23s", w[0], w[1], w[2], w[3]);
    *why = "terrain build [pose z, default +20] [nav] | terrain free | terrain status | terrain rays | terrain shape";
    *z = DS_TB_POSE_Z;
    *nav = 0;
    if (n < 1) return 0;
    if (!strcmp(w[0], "free")) return n == 1 ? 2 : 0;
    if (!strcmp(w[0], "status")) return n == 1 ? 3 : 0;
    if (!strcmp(w[0], "rays")) return n == 1 ? 4 : 0;   /* 0.2.146 */
    if (!strcmp(w[0], "shape")) return n == 1 ? 5 : 0;  /* 0.2.146 */
    if (!strcmp(w[0], "mat")) return n == 1 ? 6 : 0;    /* 0.2.146 */
    if (!strcmp(w[0], "look")) return n == 2 ? 7 : 0;   /* 0.2.147: look <hash> */
    if (!strcmp(w[0], "globals")) return n == 1 ? 8 : 0; /* 0.2.149: read only */
    if (!strcmp(w[0], "heights")) return n == 1 ? 9 : 0; /* 0.2.149: read only */
    if (strcmp(w[0], "build")) return 0;
    if (n > 3) return 1; /* 0.2.146: the options are DsTbParseOpts' */
    for (int i = 1; i < n; i++)
    {
        if (!strcmp(w[i], "nav")) { if (*nav) return 0; *nav = 1; continue; }
        if (!strcmp(w[i], "nostamps") || !strcmp(w[i], "stampsonly") || !strcmp(w[i], "nolook") || !strcmp(w[i], "timeoutphys")) continue; /* DsTbParseOpts' */
        if (!strcmp(w[i], "mat") || !strcmp(w[i], "size") || !strcmp(w[i], "lu")) { i++; continue; } /* 0.2.147 / 0.2.149: DsTbParseOpts' */
        if (!strcmp(w[i], "zr")) { i += 2; continue; }                          /* 0.2.147: DsTbParseOpts' */
        if (i != 1) return 0; /* z first */
        char* end = NULL;
        float v = strtof(w[i], &end);
        *why = "the pose z must be a number within +-2000";
        if (!*w[i] || *end || !isfinite(v) || fabsf(v) > DS_TB_POSE_Z_MAX) return 0;
        *z = v;
    }
    *why = "";
    return 1;
}

/* 1. the packages: the set a REAL swamp mission has loaded (the second swamp run's pkghas, the lead; 2a42fc886c2ceabe and
 * 301da38b32cade7c were not loaded there) */
#define DS_TB_PACKAGE_WAIT 90.0f
static const struct { uint64_t id; const char* name; } kDsTbPackages[] = {
    {0x882B9B3DA32EA8C3ull, "env_swamp_shared: the terrain material"},
    {0xFA226BC4DEFBFDC3ull, "the swamp stamp terrain units and props"},
    {0x2F592487AC8C57A5ull, "the swamp terrain look"},
    {0x715DCC69BF13ACB0ull, "base_environments"},
};
#define DS_TB_PACKAGES_N (sizeof kDsTbPackages / sizeof kDsTbPackages[0])

/* 2. the stamp terrain units: the Compiler's 3 best named ones in fa226bc4defbfdc3 (loaded in a real swamp; the mission keeps
 * no stamp units, so no mission poses exist - swamp2-analysis/swamp_terrain_units.tsv). Poses are the Compiler's proposals in
 * the SE wedge's Z1, clear of the walk path and lanes, >= 80 m apart: m from the platform centre (the room sits at the world
 * origin, so this is the terrain's frame within a few metres); z = pose z + 500 (Code Research: the unit's terrain node sits at
 * its own -500; = the floor at the default pose z), identity rotation, scale 1. The first is the create's unit (GUESS). */
typedef struct DsTbStamp { uint64_t unit; float x, y; const char* name; } DsTbStamp;
static const DsTbStamp kDsTbStamps[] = {
    {0x0C499717E97D636Dull, 346.5f, -289.9f, "71.5 m, grid 144: a mound and a dip (GUESS -1.7..+2.9 m)"},
    {0x78026D36D9A9ACC6ull, 339.4f, -396.0f, "43.5 m, grid 88: a mound (GUESS +3.8 m)"},
    {0xB1B38A38BB0D845Aull, 452.5f, -396.0f, "31.5 m, grid 64: a dip (GUESS -1.3 m)"},
};
#define DS_TB_STAMPS_N (sizeof kDsTbStamps / sizeof kDsTbStamps[0])
#define DS_TB_STAMP_DZ 500.0f /* the unit's terrain node sits at its own -500 */
#define DS_TB_UNITS_CAP 48 /* 0.2.153t2: the 8 regions' stamps */

/* 4. the viewports, in order (GUESS from KickTerrainMerge's queue, minus the generator-only inputs), each kept 3 frames */
static const char* const kDsTbViewports[] = {
    "terrain_generator_clear", "terrain_generator_heightmap", "terrain_generator_stamps", "terrain_generator_smooth_heightmap",
    "terrain_generator_materials", "terrain_generator_finalize", "terrain_generator_capture_height",
};
#define DS_TB_VIEWPORTS_N (sizeof kDsTbViewports / sizeof kDsTbViewports[0])
#define DS_TB_FRAMES 3

/* 5.1 the runtime terrain's arguments (VERIFIED, the live swamp record) */
#define DS_TB_MATERIAL 0xF83B2698E4B13C7Dull /* the swamp terrain material */
#define DS_TB_ID "default"                  /* murmur("default") >> 32 = 0xF2760503, the live R+0x48 */
#define DS_TB_HEIGHTS "generated_heightmap" /* 0x2A9E3232 */
#define DS_TB_MATS "generated_materials"    /* 0x95E7E3AC */
#define DS_TB_HALF 2047.5f
#define DS_TB_ZMIN 0.0f
#define DS_TB_ZMAX 1000.0f
#define DS_TB_FLAG 1u

/* the pose: identity rotation, translation (0, 0, z) */
static inline void DsTbPose(float z, float out[16])
{
    memset(out, 0, 16 * sizeof(float));
    out[0] = out[5] = out[10] = out[15] = 1;
    out[14] = z;
}

/* A ray that crosses a terrain's whole height range whether its range is world z or above a base anywhere from -500 (the
 * game's pose) to the range's own min: from zmax + margin down to zmin - 500 - margin. A bad range (not finite, max <= min)
 * falls back to +600 down to -600. 0.2.145 (the Tester's note on tcap: its rays started at +600 under a range to 1000). */
#define DS_TB_RAY_MARGIN 50.0f
static inline void DsTbRaySpan(float zmin, float zmax, float* top, float* reach)
{
    if (!isfinite(zmin) || !isfinite(zmax) || zmax <= zmin) { *top = 600.0f; *reach = 1200.0f; return; }
    *top = zmax + DS_TB_RAY_MARGIN;
    *reach = *top - (zmin - 500.0f - DS_TB_RAY_MARGIN);
}

/* 1 when the package is one `terrain build` loads (Tester N1: unpkg is refused on these once a terrain is built - the
 * never-destroyed terrain uses its material) */
static inline int DsTbIsPackage(uint64_t id)
{
    for (size_t k = 0; k < DS_TB_PACKAGES_N; k++)
        if (kDsTbPackages[k].id == id) return 1;
    return 0;
}

/* ---- 0.2.146: Code Research's run-1 read-backs ------------------------------------------------------------------ */
/* `terrain rays`: the world points (the origin, then outside our 2 km floor, inside the terrain's +-2047.5) and the span */
/* Code Research named (2100, 0) ..., 52 m past the terrain's own +-2047.5 edge; so 2000 (and 1400, 1400): outside our floor
 * (its octagon ends at an apothem of 1000), inside the terrain */
static const float kDsTbRayPoints[][2] = {{0, 0}, {2000, 0}, {0, 2000}, {-2000, 0}, {1400, 1400}};
#define DS_TB_RAY_POINTS_N (sizeof kDsTbRayPoints / sizeof kDsTbRayPoints[0])
#define DS_TB_RAYS_TOP 1500.0f
#define DS_TB_RAYS_BOTTOM -600.0f

/* `terrain shape`: the heightfield shape's vtable (helldivers2.exe + this, VERIFIED from RTTI) and the walk's limits */
#define DS_TB_HF_VTABLE_RVA 0x14A49F8u
#define DS_TB_WALK_ROOT_BYTES 0x200u
#define DS_TB_WALK_BYTES 0x200u /* Code Research: 0x200 of every object */
#define DS_TB_WALK_DEPTH 3
#define DS_TB_WALK_CAP 300

/* a heap-like pointer: 8-aligned, in the user address range, not inside the exe image */
static inline int DsTbHeapLike(uint64_t p, uint64_t exe_lo, uint64_t exe_hi)
{
    return p > 0x10000ull && p < 0x7FF000000000ull && !(p & 7) && !(p >= exe_lo && p < exe_hi);
}

/* The walk: the root object (root_bytes read), then each heap-like qword of an object as a child object (bytes read), to
 * `depth` levels below the root, `cap` objects at most, each visited once. out[k]: the object, its first qword (the vtable),
 * its level, its parent. The objects found (the root included), or -1 when the root is unreadable. Reads only. */
typedef int (*DsTbRead)(void* ctx, uint64_t at, void* out, size_t n);
typedef struct DsTbObj { uint64_t addr, vt, parent; int depth; } DsTbObj;
static inline int DsTbWalk(DsTbRead rd, void* ctx, uint64_t root, uint32_t root_bytes, uint32_t bytes, int depth, uint64_t exe_lo, uint64_t exe_hi,
    DsTbObj* out, int cap)
{
    static uint64_t buf[DS_TB_WALK_ROOT_BYTES / 8];
    if (cap < 1 || root_bytes > sizeof buf || bytes > sizeof buf || rd(ctx, root, buf, root_bytes)) return -1;
    int n = 0;
    out[n++] = (DsTbObj){root, buf[0], 0, 0};
    for (int at = 0; at < n; at++)
    {
        if (out[at].depth >= depth) continue;
        uint32_t size = out[at].depth == 0 ? root_bytes : bytes;
        if (rd(ctx, out[at].addr, buf, size)) continue;
        for (uint32_t q = 0; q < size / 8 && n < cap; q++)
        {
            uint64_t p = buf[q], vt = 0;
            if (!DsTbHeapLike(p, exe_lo, exe_hi)) continue;
            int seen = 0;
            for (int k = 0; k < n && !seen; k++) seen = out[k].addr == p;
            if (seen || rd(ctx, p, &vt, 8)) continue;
            out[n++] = (DsTbObj){p, vt, out[at].addr, out[at].depth + 1};
        }
    }
    return n;
}

/* The shape's AABB by pattern (Code Research, GUESS: Havok is y-up): a 16-byte-aligned pair of float4s whose lanes 0 and 2
 * are +-half (within 1 m). Lane 1 of the pair = the height min / max. 1 found (*ymin, *ymax, *at = the byte offset). */
static inline int DsTbFindAabb(const float* f, size_t n_floats, float half, float* ymin, float* ymax, size_t* at)
{
    for (size_t i = 0; i + 8 <= n_floats; i += 4)
    {
        const float* a = f + i;
        const float* b = f + i + 4;
        if (fabsf(fabsf(a[0]) - half) < 1 && fabsf(fabsf(a[2]) - half) < 1 && fabsf(fabsf(b[0]) - half) < 1 && fabsf(fabsf(b[2]) - half) < 1
            && isfinite(a[1]) && isfinite(b[1]))
        {
            *ymin = a[1] < b[1] ? a[1] : b[1];
            *ymax = a[1] < b[1] ? b[1] : a[1];
            *at = i * 4;
            return 1;
        }
    }
    return 0;
}

/* An hkArray of the heightfield's samples by pattern: {u64 ptr, u32 size, u32 capacity|flags} with size 4096^2 or 4095^2.
 * 1 found (*ptr, *size, *at = the byte offset). */
static inline int DsTbFindSamples(const uint8_t* b, size_t n, uint64_t* ptr, uint32_t* size, size_t* at)
{
    for (size_t o = 0; o + 16 <= n; o += 8)
    {
        uint64_t p;
        uint32_t s;
        memcpy(&p, b + o, 8);
        memcpy(&s, b + o + 8, 4);
        if (p && (s == 4096u * 4096u || s == 4095u * 4095u)) { *ptr = p; *size = s; *at = o; return 1; }
    }
    return 0;
}

/* 0.2.147 the stamp look: the materials whose package is known (so it is checked resident before the swap) */
static const struct { uint64_t material, package; const char* name; } kDsTbLooks[] = {
    {0xF83B2698E4B13C7Dull, 0x882B9B3DA32EA8C3ull, "the swamp terrain material (env_swamp_shared)"},
    {0x186581B7DC68C3E5ull, 0x2F592487AC8C57A5ull, "a swamp terrain-look layer"},
};
/* the package of a known look material, else 0 (an unknown one: a GUESS, no check) */
static inline uint64_t DsTbLookPackage(uint64_t material)
{
    for (size_t k = 0; k < sizeof kDsTbLooks / sizeof kDsTbLooks[0]; k++)
        if (kDsTbLooks[k].material == material) return kDsTbLooks[k].package;
    return 0;
}

/* "look <hash>" -> the material (with or without 0x); 0 bad */
static inline uint64_t DsTbParseLook(const char* args)
{
    char w0[16] = "", w1[24] = "", w2[8] = "";
    if (sscanf(args, "%15s %23s %7s", w0, w1, w2) != 2 || strcmp(w0, "look")) return 0;
    const char* h = (w1[0] == '0' && (w1[1] == 'x' || w1[1] == 'X')) ? w1 + 2 : w1;
    char* e = NULL;
    if (!*h || strspn(h, "0123456789abcdefABCDEF") != strlen(h) || strlen(h) > 16) return 0; /* B2: hex digits only, no sign */
    uint64_t m = strtoull(h, &e, 16);
    return e && !*e ? m : 0;
}

/* A terrain's material swap is OK when both instance pointers changed and its key stayed (Code Research: set_material's
 * out value is 0 for stamps, so it is not the read-back) */
static inline int DsTbLookOk(uint32_t key0, uint32_t key1, uint64_t a0, uint64_t a1, uint64_t b0, uint64_t b1)
{
    return key0 == key1 && a0 != a1 && b0 != b1 && a1 && b1;
}

/* 0.2.147 (B2): set_material may be called only when the material itself is resident (PpCanGet == 1, whatever the package
 * table says) and, for a known material, its package is loaded; anything else is no call (0x2F6A10 reads [NULL+4]) */
static inline int DsTbLookMay(uint64_t pkg, int pkg_loaded, int material_can)
{
    return material_can == 1 && (!pkg || pkg_loaded == 1);
}

/* 1 when a viewport name is of the terrain generator family (rgen's allowlist from 0.2.145: the lead) */
static inline int DsTbIsGenerator(const char* name)
{
    static const char prefix[] = "terrain_generator_";
    size_t n = strlen(name);
    return n > sizeof prefix - 1 && !strncmp(name, prefix, sizeof prefix - 1);
}

#endif
