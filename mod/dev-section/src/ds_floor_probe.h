/* ds_floor_probe.h (Backend, 0.2.137 floor-probe): the pure parts of the floor probe's dev commands (uspawn / ray / grid /
 * ufree / fps), so they can be tested offline: the pose with yaw and scale, a matrix's basis lengths, the grid layout and
 * its cap, the frame-time window, and the uspawn / grid argument parsing. No game calls here; main.c (FP*, CmdRun) does
 * the spawns, the reads and the log lines. Matrices are the engine's: 16 floats, rows = x, y, z axes, then the position
 * (as the platform's and the spawn command's poses). */
#ifndef DS_FLOOR_PROBE_H
#define DS_FLOOR_PROBE_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DS_FP_CAP 4096          /* units the probe holds at once (uspawn + grid) */
#define DS_FP_PITCH_X 19.926f   /* the section pitch (PLAT_DX, PLAT_DY) */
#define DS_FP_PITCH_Y 15.94f
#define DS_FP_FPS_WINDOW 5.0f   /* s of frames the fps command averages */

/* The pose at (x, y, z), turned `yaw_deg` about +z, its axes scaled by (sx, sy, sz): the scale folded into the rows. */
/* 0.2.141: the pose with a full rotation R = Rz(yaw) Ry(-pitch) Rx(roll) times diag(s), the scaled axes in the rows (as
 * before). yaw turns about +z (x toward y); pitch then lifts the local +x up; roll then lifts the local +y up. With
 * pitch = roll = 0 it is exactly the yaw-only pose (cos 0 = 1, sin 0 = 0). The rows stay orthogonal: no shear. */
static inline void DsFpPose3(float out[16], float x, float y, float z, float yaw_deg, float pitch_deg, float roll_deg, float sx, float sy,
    float sz)
{
    float ry = yaw_deg * 3.14159265f / 180.0f, rp = pitch_deg * 3.14159265f / 180.0f, rr = roll_deg * 3.14159265f / 180.0f;
    float cy = cosf(ry), sy_ = sinf(ry), cp = cosf(rp), sp = sinf(rp), cr = cosf(rr), sr = sinf(rr); /* as the yaw-only pose did */
    /* the local axes: Ry(-p) Rx(r) e_x / e_y / e_z, then Rz(y) */
    float ax[3] = {cp, 0, sp}, ay[3] = {-sp * sr, cr, cp * sr}, az[3] = {-sp * cr, -sr, cp * cr};
    const float m[16] = {
        (cy * ax[0] - sy_ * ax[1]) * sx, (sy_ * ax[0] + cy * ax[1]) * sx, ax[2] * sx, 0,
        (cy * ay[0] - sy_ * ay[1]) * sy, (sy_ * ay[0] + cy * ay[1]) * sy, ay[2] * sy, 0,
        (cy * az[0] - sy_ * az[1]) * sz, (sy_ * az[0] + cy * az[1]) * sz, az[2] * sz, 0,
        x, y, z, 1};
    for (int k = 0; k < 16; k++) out[k] = m[k] + 0.0f; /* 0.2.142 (Tester, cosmetic): -0.0 -> +0.0, so memcmp agrees too */
}

static inline void DsFpPose(float out[16], float x, float y, float z, float yaw_deg, float sx, float sy, float sz)
{
    DsFpPose3(out, x, y, z, yaw_deg, 0, 0, sx, sy, sz);
}

/* The angles back from a pose's rows (scale divided out): yaw, pitch, roll in degrees (pitch within +-90). */
static inline void DsFpAngles(const float m[16], float* yaw, float* pitch, float* roll)
{
    float lx = sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]), ly = sqrtf(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]);
    float lz = sqrtf(m[8] * m[8] + m[9] * m[9] + m[10] * m[10]);
    float sp = m[2] / lx;
    if (sp > 1) sp = 1;
    if (sp < -1) sp = -1;
    *pitch = asinf(sp) * 180.0f / 3.14159265f;
    *yaw = atan2f(m[1], m[0]) * 180.0f / 3.14159265f;
    *roll = atan2f(m[6] / ly, m[10] / lz) * 180.0f / 3.14159265f;
}

/* The largest angle (degrees) between a pose's axis rows and another's, scale divided out: the rotation's error. */
static inline float DsFpAxisError(const float a[16], const float b[16])
{
    float worst = 0;
    for (int r = 0; r < 3; r++)
    {
        const float* p = a + r * 4;
        const float* q = b + r * 4;
        float lp = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]), lq = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        if (lp <= 0 || lq <= 0) return 180;
        float c = (p[0] * q[0] + p[1] * q[1] + p[2] * q[2]) / (lp * lq);
        if (c > 1) c = 1;
        if (c < -1) c = -1;
        float e = acosf(c) * 180.0f / 3.14159265f;
        if (e > worst) worst = e;
    }
    return worst;
}

/* The 8 world corners of a box with local half sizes (hx, hy, hz) under a pose (its rows carry the scale). */
static inline void DsFpCorners(const float m[16], float hx, float hy, float hz, float out[8][3])
{
    for (int k = 0; k < 8; k++)
    {
        float u = k & 1 ? hx : -hx, v = k & 2 ? hy : -hy, w = k & 4 ? hz : -hz;
        for (int c = 0; c < 3; c++) out[k][c] = m[12 + c] + u * m[c] + v * m[4 + c] + w * m[8 + c];
    }
}

/* The lengths of a matrix's three axis rows (its scale, for a rotation times a scale). */
static inline void DsFpBasisLengths(const float m[16], float out[3])
{
    for (int k = 0; k < 3; k++) out[k] = sqrtf(m[k * 4] * m[k * 4] + m[k * 4 + 1] * m[k * 4 + 1] + m[k * 4 + 2] * m[k * 4 + 2]);
}

/* How many units a grid of nx * ny spawns when `held` are already held (0 for a bad size): at most DS_FP_CAP in all. */
static inline int DsFpGridCount(int nx, int ny, int held)
{
    if (nx <= 0 || ny <= 0 || nx > DS_FP_CAP || ny > DS_FP_CAP || held < 0 || held >= DS_FP_CAP) return 0;
    long want = (long)nx * ny, room = DS_FP_CAP - held;
    return (int)(want < room ? want : room);
}

/* Grid unit i (row-major along x): its offset from the platform centre, (x0, y0) + (i % nx, i / nx) * the pitch. */
static inline void DsFpGridAt(int i, int nx, float x0, float y0, float* dx, float* dy)
{
    *dx = x0 + (float)(i % nx) * DS_FP_PITCH_X;
    *dy = y0 + (float)(i / nx) * DS_FP_PITCH_Y;
}

/* The fps window: frames' dt summed until DS_FP_FPS_WINDOW s have passed. */
typedef struct DsFpFps { int on, frames; float sum, worst; } DsFpFps;
static inline void DsFpFpsStart(DsFpFps* f) { f->on = 1; f->frames = 0; f->sum = f->worst = 0; }
/* One frame; 1 when the window is full (then avg / worst are final and the window is off). dt <= 0 is not a frame. */
static inline int DsFpFpsAdd(DsFpFps* f, float dt, float* avg_ms, float* worst_ms)
{
    if (!f->on || !(dt > 0)) return 0;
    f->frames++;
    f->sum += dt;
    if (dt > f->worst) f->worst = dt;
    if (f->sum < DS_FP_FPS_WINDOW) return 0;
    f->on = 0;
    *avg_ms = f->sum / (float)f->frames * 1000.0f;
    *worst_ms = f->worst * 1000.0f;
    return 1;
}

/* ---- strict parsing (0.2.137, Tester F1-F4): every word must be wholly a number; bounds on every value ---------------- */
#define DS_FP_MAX_XY 1800.0f  /* |dx|, |dy|, |x0|, |y0| (m; 0.2.138: the floor2k guard, DS_F2K_GUARD; main.c also tests the radius) */
#define DS_FP_MAX_Z 500.0f    /* |dz| (m) */
#define DS_FP_MAX_YAW 3600.0f /* |yaw| (degrees) */
#define DS_FP_MIN_S 0.01f     /* scale per axis */
#define DS_FP_MAX_S 100.0f
#define DS_FP_WORDS 10

/* Splits `args` into at most DS_FP_WORDS words of < 24 chars; the count, or -1 when there are more or one is longer. */
static inline int DsFpWords(const char* args, char w[DS_FP_WORDS][24])
{
    int n = 0;
    for (const char* s = args; *s;)
    {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s) break;
        size_t len = 0;
        while (s[len] && s[len] != ' ' && s[len] != '\t') len++;
        if (n == DS_FP_WORDS || len >= 24) return -1;
        memcpy(w[n], s, len);
        w[n][len] = 0;
        n++;
        s += len;
    }
    return n;
}
/* A resource id: 1..16 hex digits (an optional 0x before them), not 0. */
static inline int DsFpHex(const char* s, uint64_t* out)
{
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    size_t n = strlen(s);
    if (!n || n > 16) return 0;
    uint64_t v = 0;
    for (size_t i = 0; i < n; i++)
    {
        char c = s[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return 0;
        v = v << 4 | (uint64_t)d;
    }
    *out = v;
    return v != 0;
}
/* A finite number, wholly the word, |v| <= max. */
static inline int DsFpNum(const char* s, float max, float* out)
{
    char* end = NULL;
    float v = strtof(s, &end);
    if (end == s || *end || !isfinite(v) || fabsf(v) > max) return 0;
    *out = v;
    return 1;
}
/* An integer 1..max, wholly the word. */
static inline int DsFpInt(const char* s, int max, int* out)
{
    char* end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end || v < 1 || v > max) return 0;
    *out = (int)v;
    return 1;
}

/* The reasons a parse names (static text; each names its limit). */
#define DS_FP_WHY_WORDS "wrong number of words (or a word of 24+ chars)"
#define DS_FP_WHY_HEX "the resource must be 1-16 hex digits, not 0"
#define DS_FP_WHY_XY "dx / dy / x0 / y0 must be a number within +-1800 m (the floor2k guard)"
#define DS_FP_WHY_Z "dz must be a number within +-500 m"
#define DS_FP_WHY_YAW "yaw must be a number within +-3600 degrees"
#define DS_FP_WHY_TILT "pitch / roll must be numbers within +-90 degrees"
#define DS_FP_MAX_TILT 90.0f
#define DS_FP_WHY_S "each scale must be a number in 0.01..100"
#define DS_FP_WHY_N "nx / ny must be whole numbers in 1..4096"

/* "uspawn <resource hex> <dx> <dy> [dz] [yaw] [pitch] [roll] [s | sx sy sz]" (0.2.141; the words after the command):
 * 3..7 words = up to roll, 8 = + one scale for all three axes, 10 = + three scales; 9 (two scales) is refused. The
 * yaw-only forms (up to 5 words) mean what they did; the 0.2.137..0.2.140 scale forms (6 / 8 words) now need "0 0" for
 * pitch and roll before the scale. 1 when the line is good; else 0 and *why names the limit. */
typedef struct DsFpSpawnArgs { uint64_t resource; float dx, dy, dz, yaw, pitch, roll, s[3]; } DsFpSpawnArgs;
static inline int DsFpParseUspawn(const char* args, DsFpSpawnArgs* a, const char** why)
{
    char w[DS_FP_WORDS][24];
    int n = DsFpWords(args, w);
    *why = DS_FP_WHY_WORDS;
    if (n < 3 || n == 9 || n > 10) return 0; /* n 9 = two scales */
    *why = DS_FP_WHY_HEX;
    if (!DsFpHex(w[0], &a->resource)) return 0;
    a->dz = a->yaw = a->pitch = a->roll = 0;
    a->s[0] = a->s[1] = a->s[2] = 1;
    *why = DS_FP_WHY_XY;
    if (!DsFpNum(w[1], DS_FP_MAX_XY, &a->dx) || !DsFpNum(w[2], DS_FP_MAX_XY, &a->dy)) return 0;
    *why = DS_FP_WHY_Z;
    if (n > 3 && !DsFpNum(w[3], DS_FP_MAX_Z, &a->dz)) return 0;
    *why = DS_FP_WHY_YAW;
    if (n > 4 && !DsFpNum(w[4], DS_FP_MAX_YAW, &a->yaw)) return 0;
    *why = DS_FP_WHY_TILT;
    if (n > 5 && !DsFpNum(w[5], DS_FP_MAX_TILT, &a->pitch)) return 0;
    if (n > 6 && !DsFpNum(w[6], DS_FP_MAX_TILT, &a->roll)) return 0;
    *why = DS_FP_WHY_S;
    for (int k = 0; k < 3 && n > 7; k++)
        if (!DsFpNum(w[n == 8 ? 7 : 7 + k], DS_FP_MAX_S, &a->s[k]) || a->s[k] < DS_FP_MIN_S) return 0;
    *why = "";
    return 1;
}

/* "unpkg <package hex>" (0.2.141; the words after the command): 1 good, else 0 and *why. */
static inline int DsFpParseUnpkg(const char* args, uint64_t* package, const char** why)
{
    char w[DS_FP_WORDS][24];
    int n = DsFpWords(args, w);
    *why = "unpkg <package hex>";
    if (n != 1) return 0;
    *why = DS_FP_WHY_HEX;
    if (!DsFpHex(w[0], package) || !*package) return 0;
    *why = "";
    return 1;
}

/* Whether unpkg may release now: "" when it may, else why not. ours = we asked for it through RequestPackages with
 * `pkg` this session (a reference HellForge's load_package, the pod or the game holds is not ours to drop); units /
 * level = probe units / a level still held (we can't tell which package a unit came from, so any held unit refuses). */
static inline const char* DsFpUnpkgMay(int ours, int units, int level)
{
    if (!ours) return "not asked for with `pkg` this session (HellForge, the pod or the game holds it): not ours to release";
    if (units) return "probe units are still held: ufree first";
    if (level) return "a level is still held: level free first";
    return "";
}

/* 0.2.142 (Tester N1, N2): the whole gate. As DsFpUnpkgMay, and also refused once any `spawn` / `vds` ran this ship
 * visit (their entities' packages are not tracked: they could be this one), and for a package whose level was left
 * loaded on a ship leave and was still counted on the next arrival. */
static inline const char* DsFpUnpkgMayAll(int ours, int units, int level, int spawned, int level_kept)
{
    const char* why = DsFpUnpkgMay(ours, units, level);
    if (*why) return why;
    if (spawned) return "a `spawn` / `vds` ran this ship visit (its entities' packages are not tracked): leave the ship first";
    if (level_kept) return "its level was left loaded on a ship leave and is still counted: not released";
    return "";
}

/* N2: the level counted on arrival as it was with ours loaded (or more): it survived the leave (GUESS: the count is
 * the world's level list, as `level load` reads it); an unreadable count counts as survived (the safe side) */
static inline int DsFpLevelSurvived(uint32_t now, uint32_t with_ours)
{
    return now == 0xFFFFFFFFu || now >= with_ours;
}

/* The read-back of one release: the package's reference entry before -> after (found 1 / 0, its count). OK when the
 * count fell by one, or the entry is gone from a count of 1. */
static inline int DsFpUnpkgOk(int found0, uint64_t count0, int found1, uint64_t count1)
{
    if (found0 != 1 || !count0) return 0;
    if (count0 == 1) return found1 == 0 || (found1 == 1 && count1 == 0);
    return found1 == 1 && count1 + 1 == count0;
}

/* The package's state 2 s after a release (ReleasePackages QUEUES the unload at a count of 0, Code Research): a count
 * of 1 released must read unloaded (0); a higher count must still read loaded (1). -1 (not readable) is never OK. */
static inline int DsFpUnpkgLoadedOk(uint64_t count0, int has)
{
    if (has < 0) return 0;
    return count0 == 1 ? has == 0 : has == 1;
}

/* ---- 0.2.141 rtcheck: one key's lookup in the renderer's table (Code Research, VERIFIED from 0x1AABE0's own lookup;
 * NOT the game's find-or-insert 0xA6E30). Entries of 32 bytes: +0x00 key (u32), +0x08 value (u64), +0x18 next (u32:
 * 0xFFFFFFFE an empty slot, 0x7FFFFFFF the chain's end). Reads only, through `rd` (0 = read). 1 found (*value), 0 absent,
 * -1 unreadable or no end within `buckets` steps. */
typedef int (*DsFpRead)(void* ctx, uint64_t at, void* out, size_t n);
#define DS_FP_RT_EMPTY 0xFFFFFFFEu
#define DS_FP_RT_END 0x7FFFFFFFu
static inline int DsFpRtFind(DsFpRead rd, void* ctx, uint64_t entries, uint32_t count, uint32_t buckets, uint32_t key, uint64_t* value)
{
    uint8_t e[32];
    *value = 0;
    if (!count || !buckets) return 0;
    if (!entries) return -1;
    uint32_t i = key % buckets;
    if (rd(ctx, entries + (uint64_t)i * 32, e, sizeof e)) return -1;
    uint32_t next;
    memcpy(&next, e + 0x18, 4);
    if (next == DS_FP_RT_EMPTY) return 0;
    for (uint32_t step = 0; step <= buckets; step++)
    {
        uint32_t k;
        memcpy(&k, e, 4);
        memcpy(&next, e + 0x18, 4);
        if (k == key) { memcpy(value, e + 8, 8); return 1; }
        if (next == DS_FP_RT_END) return 0;
        i = next;
        if (rd(ctx, entries + (uint64_t)i * 32, e, sizeof e)) return -1;
    }
    return -1;
}

/* "level load <level hex> <dx> <dy> [dz] [yaw]" / "level free" (0.2.141; the words after "level"). 1 load, 2 free, 0
 * bad (and *why). */
typedef struct DsFpLevelArgs { uint64_t level; float dx, dy, dz, yaw; } DsFpLevelArgs;
static inline int DsFpParseLevel(const char* args, DsFpLevelArgs* a, const char** why)
{
    char w[DS_FP_WORDS][24];
    int n = DsFpWords(args, w);
    *why = "level load <level hex> <dx> <dy> [dz] [yaw] | level free";
    if (n == 1 && !strcmp(w[0], "free")) return 2;
    if (n < 4 || n > 6 || strcmp(w[0], "load")) return 0;
    *why = DS_FP_WHY_HEX;
    if (!DsFpHex(w[1], &a->level)) return 0;
    a->dz = a->yaw = 0;
    *why = DS_FP_WHY_XY;
    if (!DsFpNum(w[2], DS_FP_MAX_XY, &a->dx) || !DsFpNum(w[3], DS_FP_MAX_XY, &a->dy)) return 0;
    *why = DS_FP_WHY_Z;
    if (n > 4 && !DsFpNum(w[4], DS_FP_MAX_Z, &a->dz)) return 0;
    *why = DS_FP_WHY_YAW;
    if (n > 5 && !DsFpNum(w[5], DS_FP_MAX_YAW, &a->yaw)) return 0;
    *why = "";
    return 1;
}

/* "grid <resource hex> <nx> <ny> <x0> <y0> [dz]" (the words after the command). 1 when good; else 0 and *why. */
typedef struct DsFpGridArgs { uint64_t resource; int nx, ny; float x0, y0, dz; } DsFpGridArgs;
static inline int DsFpParseGrid(const char* args, DsFpGridArgs* a, const char** why)
{
    char w[DS_FP_WORDS][24];
    int n = DsFpWords(args, w);
    a->dz = 0;
    *why = DS_FP_WHY_WORDS;
    if (n != 5 && n != 6) return 0;
    *why = DS_FP_WHY_HEX;
    if (!DsFpHex(w[0], &a->resource)) return 0;
    *why = DS_FP_WHY_N;
    if (!DsFpInt(w[1], DS_FP_CAP, &a->nx) || !DsFpInt(w[2], DS_FP_CAP, &a->ny)) return 0;
    *why = DS_FP_WHY_XY;
    if (!DsFpNum(w[3], DS_FP_MAX_XY, &a->x0) || !DsFpNum(w[4], DS_FP_MAX_XY, &a->y0)) return 0;
    *why = DS_FP_WHY_Z;
    if (n == 6 && !DsFpNum(w[5], DS_FP_MAX_Z, &a->dz)) return 0;
    *why = "";
    return 1;
}

/* "ray <dx> <dy>" (the words after the command). 1 when good; else 0 and *why. */
/* 0.2.146 `ray <dx> <dy> <z0> <len>`: a free ray, its start z (world) and length given. 1 good; else 0 and *why. */
#define DS_FP_RAY_Z_MAX 3000.0f
#define DS_FP_RAY_Z_MIN -1000.0f /* 0.2.147: the free ray's start z, -1000 .. +2000 */
#define DS_FP_RAY_Z_TOP 2000.0f
#define DS_FP_RAY_LEN_MAX 5000.0f
#define DS_FP_RAY_XY_MAX 2047.5f /* 0.2.146: rays move nothing, so they reach the terrain's half-size, past the 1800 m guard */
static inline int DsFpParseRayFree(const char* args, float* dx, float* dy, float* z0, float* len, const char** why)
{
    char w[DS_FP_WORDS][24];
    *why = "ray <dx> <dy> | ray <dx> <dy> <z0 world> <length m>";
    if (DsFpWords(args, w) != 4) return 0;
    *why = "dx / dy must be numbers within +-2047.5 m (the terrain's half-size: rays move nothing)";
    if (!DsFpNum(w[0], DS_FP_RAY_XY_MAX, dx) || !DsFpNum(w[1], DS_FP_RAY_XY_MAX, dy)) return 0;
    *why = "z0 must be a number within -1000 .. +2000 (world z)";
    if (!DsFpNum(w[2], DS_FP_RAY_Z_MAX, z0) || *z0 < DS_FP_RAY_Z_MIN || *z0 > DS_FP_RAY_Z_TOP) return 0; /* 0.2.147: the lead's sane range */
    *why = "the length must be within 0 .. 5000 m";
    if (!DsFpNum(w[3], DS_FP_RAY_LEN_MAX, len) || !(*len > 0)) return 0;
    *why = "";
    return 1;
}

/* a hit of the multi-hit ray: its distance down, z, and the record's shape word (+0x20) */
typedef struct DsFpHit { float dist, z; uint32_t shape; } DsFpHit;
/* nearest first (a stable insertion sort: the query's own order kept among equal distances) */
static inline void DsFpSortHits(DsFpHit* h, int n)
{
    for (int i = 1; i < n; i++)
    {
        DsFpHit k = h[i];
        int j = i - 1;
        while (j >= 0 && h[j].dist > k.dist) { h[j + 1] = h[j]; j--; }
        h[j + 1] = k;
    }
}

static inline int DsFpParseRay(const char* args, float* dx, float* dy, const char** why)
{
    char w[DS_FP_WORDS][24];
    *why = DS_FP_WHY_WORDS;
    if (DsFpWords(args, w) != 2) return 0;
    *why = DS_FP_WHY_XY;
    if (!DsFpNum(w[0], DS_FP_MAX_XY, dx) || !DsFpNum(w[1], DS_FP_MAX_XY, dy)) return 0;
    *why = "";
    return 1;
}

#endif
