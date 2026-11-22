/* ds_capture.h (Backend, capture / 0.2.142; Riggs: capture a real swamp mission's terrain and replay it on the ship): the
 * pure parts of the read-only capture commands (tests/test_ds_capture.c). scan's grid, budget and file format;
 * the file-name guard; the unitsdump / missiondump row formats. Everything here is arithmetic and text: no game calls. */
#ifndef DS_CAPTURE_H
#define DS_CAPTURE_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DS_CAP_DIR "captures"            /* the files go in <mod folder>\captures\ */
#define DS_CAP_NAME_MAX 64
#define DS_CAP_MAX_XY 1500.0f            /* m from the anchor, either way */
#define DS_CAP_MIN_STEP 0.25f
#define DS_CAP_MAX_STEP 100.0f
#define DS_CAP_MAX_SAMPLES 1100000u      /* a 2000 m square at 2 m is 1001 x 1001 = 1,002,001 */
#define DS_CAP_RAYS_PER_TICK 2000u       /* the ray budget per tick, before the time budget */
#define DS_CAP_TICK_MS 4.0               /* and at most this long a tick */
#define DS_CAP_RAY_UP 300.0f             /* each ray starts this far over the anchor */
#define DS_CAP_RAY_REACH 800.0f          /* and looks this far down */
#define DS_CAP_UNITS_PER_TICK 2000u      /* unitsdump: unit-table slots a tick */
#define DS_CAP_MAX_UNITS 300000u

/* 1 when the name (its part before the first '.') is a Windows device: CON PRN AUX NUL COM1-9 LPT1-9, any case - with
 * or without an extension, CreateFile opens the device, not a file (0.2.142, Tester / QA: COM1 could block the game thread) */
static inline int DsCapIsDevice(const char* name)
{
    char stem[8];
    size_t n = 0;
    while (name[n] && name[n] != '.' && n < sizeof stem - 1) { char c = name[n]; stem[n] = c >= 'a' && c <= 'z' ? (char)(c - 32) : c; n++; }
    if (name[n] && name[n] != '.') return 0; /* a longer stem */
    stem[n] = 0;
    if (!strcmp(stem, "CON") || !strcmp(stem, "PRN") || !strcmp(stem, "AUX") || !strcmp(stem, "NUL")) return 1;
    return n == 4 && (!memcmp(stem, "COM", 3) || !memcmp(stem, "LPT", 3)) && stem[3] >= '1' && stem[3] <= '9';
}

/* A plain file name: 1..64 of [A-Za-z0-9_.-], not starting or ending with '.', no "..", not a device name. "" when good,
 * else why not. */
static inline const char* DsCapNameWhy(const char* name)
{
    size_t n = name ? strlen(name) : 0;
    if (!n || n > DS_CAP_NAME_MAX) return "the file name must be 1..64 characters";
    if (name[0] == '.' || strstr(name, "..")) return "the file name must not start with '.' or hold '..'";
    if (name[n - 1] == '.' || name[n - 1] == ' ') return "the file name must not end with '.' or ' ' (Windows drops them)";
    if (DsCapIsDevice(name)) return "the file name is a Windows device (CON, PRN, AUX, NUL, COM1-9, LPT1-9), with or without an extension";
    for (size_t i = 0; i < n; i++)
    {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-'))
            return "the file name may hold only letters, digits, '_', '.' and '-' (no folders)";
    }
    return "";
}

/* ---- scan <x0> <y0> <x1> <y1> <step> <file> (m from the anchor) -------------------------------------------------- */
typedef struct DsCapScanArgs { float x0, y0, x1, y1, step; uint32_t nx, ny; char file[DS_CAP_NAME_MAX + 1]; } DsCapScanArgs;

static inline int DsCapNum(const char* s, float lim, float* out)
{
    char* end = NULL;
    float v = strtof(s, &end);
    if (!s[0] || !end || *end || !isfinite(v) || fabsf(v) > lim) return 0;
    *out = v;
    return 1;
}

/* the samples along one axis: from a to b inclusive at step (b - a < step / 1000 past a whole step counts in) */
static inline uint32_t DsCapCount(float a, float b, float step)
{
    double n = floor(((double)b - (double)a) / (double)step + 1e-3);
    return n < 0 ? 0 : (uint32_t)n + 1;
}

static inline int DsCapParseScan(const char* args, DsCapScanArgs* a, const char** why)
{
    char w[7][32];
    int n = sscanf(args, "%31s %31s %31s %31s %31s %31s %31s", w[0], w[1], w[2], w[3], w[4], w[5], w[6]);
    *why = "scan <x0> <y0> <x1> <y1> <step> <file> (m from the anchor)";
    if (n != 6) return 0;
    *why = "x / y must be numbers within +-1500 m of the anchor";
    if (!DsCapNum(w[0], DS_CAP_MAX_XY, &a->x0) || !DsCapNum(w[1], DS_CAP_MAX_XY, &a->y0) || !DsCapNum(w[2], DS_CAP_MAX_XY, &a->x1)
        || !DsCapNum(w[3], DS_CAP_MAX_XY, &a->y1)) return 0;
    *why = "x1 / y1 must be greater than x0 / y0";
    if (!(a->x1 > a->x0) || !(a->y1 > a->y0)) return 0;
    *why = "step must be within 0.25 .. 100 m";
    if (!DsCapNum(w[4], DS_CAP_MAX_STEP, &a->step) || a->step < DS_CAP_MIN_STEP) return 0;
    a->nx = DsCapCount(a->x0, a->x1, a->step);
    a->ny = DsCapCount(a->y0, a->y1, a->step);
    *why = "more than 1,100,000 samples: a bigger step or a smaller area";
    if ((uint64_t)a->nx * a->ny > DS_CAP_MAX_SAMPLES) return 0;
    *why = DsCapNameWhy(w[5]);
    if (*DsCapNameWhy(w[5])) return 0;
    snprintf(a->file, sizeof a->file, "%s", w[5]);
    *why = "";
    return 1;
}

/* sample k (row-major: k = j * nx + i, x fastest) at (x, y) m from the anchor */
static inline void DsCapPoint(const DsCapScanArgs* a, uint32_t k, float* x, float* y)
{
    *x = a->x0 + (float)(k % a->nx) * a->step;
    *y = a->y0 + (float)(k / a->nx) * a->step;
}

/* how many rays this tick: the budget, never past the end */
static inline uint32_t DsCapBudget(uint32_t done, uint32_t total, uint32_t per_tick)
{
    return done >= total ? 0 : (total - done < per_tick ? total - done : per_tick);
}

/* the tenth crossed going from `before` to `after` of total (1..10), or 0 */
static inline int DsCapDecile(uint32_t before, uint32_t after, uint32_t total)
{
    if (!total || after <= before) return 0;
    uint64_t b = (uint64_t)before * 10 / total, c = (uint64_t)after * 10 / total;
    return c > b ? (int)c : 0;
}

/* the scan's game-time estimate (s) at the ray budget and a frame rate */
static inline float DsCapSeconds(uint32_t total, uint32_t per_tick, float fps)
{
    return per_tick && fps > 0 ? (float)((total + per_tick - 1) / per_tick) / fps : 0.0f;
}

/* The scan file: a 96-byte header, then nx * ny samples of 20 bytes, row-major (x fastest). Little-endian. */
#define DS_CAP_SCAN_MAGIC "DSSCAN1"
#define DS_CAP_SCAN_VERSION 1u
typedef struct DsCapScanHeader
{
    char magic[8];         /* "DSSCAN1\0" */
    uint32_t version;      /* 1 */
    uint32_t header_size;  /* 96 */
    uint32_t sample_size;  /* 20 */
    uint32_t nx, ny;       /* the grid */
    uint32_t done;         /* samples written (nx * ny when complete; fewer when stopped) */
    float x0, y0, step;    /* m from the anchor */
    float anchor[3];       /* the anchor's world position */
    float z_top, reach;    /* each ray from anchor z + RAY_UP (z_top, world), reach m down */
    uint32_t state;        /* the game state at the start (HF_STATE_*) */
    uint32_t anchor_kind;  /* 0 the platform centre (ship, room up), 1 the local Helldiver */
    uint32_t ray_slot;     /* the ray template (5: aim_query, FloorGround's) */
    uint32_t hits;         /* samples with a hit */
    uint32_t reserved[4];
} DsCapScanHeader;
typedef struct DsCapSample
{
    float z;               /* the hit's world z; NaN = no hit */
    uint32_t shape;        /* hit +0x20 (Khi's "shape") */
    uint32_t w1c, w24, w28; /* hit +0x1C / +0x24 / +0x28: raw, for Code Research (a material / surface id? GUESS) */
} DsCapSample;
_Static_assert(sizeof(DsCapScanHeader) == 96, "the scan header is 96 bytes");
_Static_assert(sizeof(DsCapSample) == 20, "a scan sample is 20 bytes");

static inline void DsCapScanHeaderInit(DsCapScanHeader* h, const DsCapScanArgs* a, const float anchor[3], uint32_t state,
    uint32_t anchor_kind, uint32_t slot)
{
    memset(h, 0, sizeof *h);
    memcpy(h->magic, DS_CAP_SCAN_MAGIC, 8);
    h->version = DS_CAP_SCAN_VERSION;
    h->header_size = sizeof *h;
    h->sample_size = sizeof(DsCapSample);
    h->nx = a->nx;
    h->ny = a->ny;
    h->x0 = a->x0;
    h->y0 = a->y0;
    h->step = a->step;
    memcpy(h->anchor, anchor, sizeof h->anchor);
    h->z_top = anchor[2] + DS_CAP_RAY_UP;
    h->reach = DS_CAP_RAY_REACH;
    h->state = state;
    h->anchor_kind = anchor_kind;
    h->ray_slot = slot;
}

/* a hit (or none) as a sample; the 44-byte hit record as FloorGround's ray returns it */
static inline void DsCapSampleFrom(DsCapSample* s, int hit, float z, const uint8_t rec[44])
{
    memset(s, 0, sizeof *s);
    s->z = hit ? z : NAN;
    if (!hit || !rec) return;
    memcpy(&s->shape, rec + 0x20, 4);
    memcpy(&s->w1c, rec + 0x1C, 4);
    memcpy(&s->w24, rec + 0x24, 4);
    memcpy(&s->w28, rec + 0x28, 4);
}

/* ---- unitsdump: one CSV row a unit ---------------------------------------------------------------------------- */
/* 0.2.144: a dump is OK only when at most half its rows have resource 0 (0.2.142's swamp dump had 13,288 of 13,288) */
static inline int DsCapResourceOk(uint32_t rows, uint32_t zero) { return rows && (uint64_t)zero * 2 <= rows; }

/* 0.2.144 (Code Research, VERIFIED: exe 0x1FC120 = UnitFromHandle, then [rax+0x30], then [rax]): a unit object's resource
 * name, read - [object+0x30] then [+0] - with the null checks 0x1FC120 does not make. 0 when any step fails. */
typedef int (*DsCapReadFn)(void* ctx, uint64_t at, void* out, size_t n);
static inline uint64_t DsCapResChain(DsCapReadFn rd, void* ctx, uint64_t object)
{
    uint64_t p = 0, v = 0;
    if (!object || rd(ctx, object + 0x30, &p, 8) || !p || rd(ctx, p, &v, 8)) return 0;
    return v;
}
#define DS_CAP_UNITS_HEAD "handle,resource,m00,m01,m02,m03,m10,m11,m12,m13,m20,m21,m22,m23,m30,m31,m32,m33\n"
static inline int DsCapUnitRow(char* out, size_t size, uint32_t handle, uint64_t resource, const float m[16])
{
    int n = snprintf(out, size, "0x%08x,0x%016llx", handle, (unsigned long long)resource);
    for (int i = 0; i < 16 && n > 0 && (size_t)n < size; i++) n += snprintf(out + n, size - (size_t)n, ",%.6g", (double)m[i]);
    if (n > 0 && (size_t)n < size) n += snprintf(out + n, size - (size_t)n, "\n");
    return n > 0 && (size_t)n < size ? n : -1;
}

/* ---- hex for the dumps ------------------------------------------------------------------------------------- */
/* n bytes as "xx xx ..." (no trailing space); the number of characters written, or -1 when it does not fit */
static inline int DsCapHex(char* out, size_t size, const uint8_t* b, size_t n)
{
    if (!size || n * 3 > size) return -1;
    size_t at = 0;
    for (size_t i = 0; i < n; i++) at += (size_t)snprintf(out + at, size - at, i ? " %02x" : "%02x", b[i]);
    return (int)at;
}

/* ---- tcap: the runtime terrain's record (Code Research, terrain-capture.md A1, VERIFIED layouts) ------------------- */
#define DS_CAP_TERRAIN_MAP 0x230550u     /* world + this: the runtime-terrain map (never call 0x1B86C0: find-or-insert) */
#define DS_CAP_TERRAIN_ENTRY 0x170u
#define DS_CAP_TERRAIN_NEXT 0x168u       /* in the entry: u32 next, 0xFFFFFFFE = an empty slot */
#define DS_CAP_TERRAIN_MAX 256u          /* the map's capacity guard */
#define DS_CAP_TERRAIN_KEEP 8            /* records kept for `tcap dump` */
#define DS_CAP_TCAP_MAX_BYTES (64u << 20) /* tcap dump: at most 64 MB */
#define DS_CAP_TCAP_CHUNK (1u << 20)     /* and 1 MB a tick */

/* 5 points inside the record's bounds (the floats at R+0x24..+0x30; taken as two corners, either order): the centre and
 * the four quarter points */
static inline void DsCapBoundsPoints(const float b[4], float pts[5][2])
{
    float x0 = fminf(b[0], b[2]), x1 = fmaxf(b[0], b[2]), y0 = fminf(b[1], b[3]), y1 = fmaxf(b[1], b[3]);
    const float f[5][2] = {{0.5f, 0.5f}, {0.25f, 0.25f}, {0.75f, 0.25f}, {0.25f, 0.75f}, {0.75f, 0.75f}};
    for (int k = 0; k < 5; k++)
    {
        pts[k][0] = x0 + (x1 - x0) * f[k][0];
        pts[k][1] = y0 + (y1 - y0) * f[k][1];
    }
}

/* 0.2.143 (Code Research A5, VERIFIED against the 0.2.142 swamp run): the record R = entry + 8 as it really is */
#define DS_CAP_R_ACTOR 0x18u
#define DS_CAP_R_SHAPE 0x20u    /* u32: the terrain body's shape id (the scan's hits carry it) */
#define DS_CAP_R_HALF 0x24u     /* 2 x f32: the half-size x / y (2047.5: +-2047.5 m round the world origin, 1 m a sample) */
#define DS_CAP_R_ZRANGE 0x2Cu   /* 2 x f32: the z range (0, 1000) */
#define DS_CAP_R_HEIGHTS 0x38u  /* the generated_heightmap target */
#define DS_CAP_R_MATS 0x40u     /* the generated_materials target */
#define DS_CAP_R_MATERIAL 0x50u /* u64: the terrain material (a biome entry's +0x218) */
#define DS_CAP_A5_TOP 600.0f    /* the rays from z +600 */
#define DS_CAP_A5_REACH 1200.0f /* down to -600 */
#define DS_CAP_SAMPLES_REACHABLE 0 /* tcap dump stays refused until the actor's Havok heightfield chain is mapped (A5) */

/* the 5 ray points round the world origin: (0, 0) and (+-half/4, +-half/4) (Code Research A5; the 0.2.142 rays used the
 * half-size as a min / max, the wrong frame) */
static inline void DsCapOriginPoints(float hx, float hy, float pts[5][2])
{
    const float f[5][2] = {{0, 0}, {-0.25f, -0.25f}, {0.25f, -0.25f}, {-0.25f, 0.25f}, {0.25f, 0.25f}};
    for (int k = 0; k < 5; k++)
    {
        pts[k][0] = f[k][0] * hx;
        pts[k][1] = f[k][1] * hy;
    }
}

/* "pkghas <id hex> [id hex ...]": 1..16 package ids (with or without 0x); 0 and *why otherwise */
#define DS_CAP_PKGHAS_MAX 16
static inline int DsCapParseIds(const char* args, uint64_t ids[DS_CAP_PKGHAS_MAX], int* n, const char** why)
{
    char w[24];
    int used = 0, k = 0;
    *n = 0;
    *why = "pkghas <package id hex> [id ...] (1..16 ids)";
    while (sscanf(args + used, "%23s%n", w, &k) == 1)
    {
        used += k;
        const char* h = (w[0] == '0' && (w[1] == 'x' || w[1] == 'X')) ? w + 2 : w;
        char* end = NULL;
        if (!*h || strlen(h) > 16) { *why = "an id must be 1..16 hex digits"; return 0; }
        uint64_t v = strtoull(h, &end, 16);
        if (*end || !v) { *why = "an id must be 1..16 hex digits, not 0"; return 0; }
        if (*n >= DS_CAP_PKGHAS_MAX) { *why = "at most 16 ids a line"; return 0; }
        ids[(*n)++] = v;
    }
    if (!*n) return 0;
    *why = "";
    return 1;
}

/* tcap dump's file: an 80-byte header, then w * h * bps raw bytes from P, as read */
#define DS_CAP_TCAP_MAGIC "DSTCAP1"
typedef struct DsCapTcapHeader
{
    char magic[8];         /* "DSTCAP1\0" */
    uint32_t version;      /* 1 */
    uint32_t header_size;  /* 80 */
    uint32_t w, h, bps;    /* the sample grid (D+0x50 / +0x54) and the bytes a sample (the command's) */
    uint32_t entry;        /* the record's index in tcap's list */
    float bounds[4];       /* R+0x24..+0x30, as read */
    uint64_t key;          /* the map entry's key */
    uint64_t p;            /* the address read from (D+0x40) */
    uint64_t bytes;        /* bytes written after the header (w * h * bps when complete) */
    uint32_t reserved[2];
} DsCapTcapHeader;
_Static_assert(sizeof(DsCapTcapHeader) == 80, "the tcap header is 80 bytes");

/* "dump <entry> <bps> <file>": 1 good (the size within 64 MB once w / h are known: DsCapTcapBytes) */
static inline int DsCapParseTcapDump(const char* args, uint32_t* entry, uint32_t* bps, char file[DS_CAP_NAME_MAX + 1], const char** why)
{
    char w[5][32];
    int n = sscanf(args, "%31s %31s %31s %31s %31s", w[0], w[1], w[2], w[3], w[4]);
    *why = "tcap dump <entry> <bytes a sample: 1, 2, 4 or 8> <file>";
    if (n != 4 || strcmp(w[0], "dump")) return 0;
    char* end = NULL;
    unsigned long e = strtoul(w[1], &end, 10), b;
    if (!*w[1] || *end || e >= DS_CAP_TERRAIN_KEEP) { *why = "the entry must be 0..7 (tcap's list)"; return 0; }
    b = strtoul(w[2], &end, 10);
    if (!*w[2] || *end || (b != 1 && b != 2 && b != 4 && b != 8)) { *why = "bytes a sample must be 1, 2, 4 or 8"; return 0; }
    if (*(*why = DsCapNameWhy(w[3]))) return 0;
    *entry = (uint32_t)e;
    *bps = (uint32_t)b;
    snprintf(file, DS_CAP_NAME_MAX + 1, "%s", w[3]);
    *why = "";
    return 1;
}

/* w * h * bps, or 0 when a size is 0, past 16384, or the total past 64 MB */
static inline uint64_t DsCapTcapBytes(uint32_t w, uint32_t h, uint32_t bps)
{
    if (!w || !h || w > 16384 || h > 16384) return 0;
    uint64_t n = (uint64_t)w * h * bps;
    return n > DS_CAP_TCAP_MAX_BYTES ? 0 : n;
}

/* ---- rtcheck all: every key of the renderer's table, bucket by bucket down its chain ------------------------------ */
typedef int (*DsCapRead)(void* ctx, uint64_t at, void* out, size_t n);
typedef int (*DsCapKeyFn)(void* ctx, uint32_t bucket, uint32_t slot, uint32_t key, uint64_t value); /* nonzero stops */
/* 0.2.142 delta: buckets [b0, b1) only, so a tick walks a slice (rtcheck all's budget). The keys seen (each chain capped
 * at `buckets` links), or -1 when unreadable; a new bucket is not started once `cap` keys were seen, and *stopped is the
 * bucket the walk stopped before (b1 when the slice is done). */
static inline int DsCapRtEachRange(DsCapRead rd, void* rctx, uint64_t entries, uint32_t buckets, uint32_t b0, uint32_t b1, uint32_t cap,
    DsCapKeyFn visit, void* vctx, uint32_t* stopped)
{
    uint8_t e[32];
    int seen = 0;
    *stopped = b0;
    if (!entries) return -1;
    if (b1 > buckets) b1 = buckets;
    for (uint32_t b = b0; b < b1; b++)
    {
        *stopped = b;
        if ((uint32_t)seen >= cap) return seen;
        uint32_t i = b, next;
        if (rd(rctx, entries + (uint64_t)i * 32, e, sizeof e)) return -1;
        memcpy(&next, e + 0x18, 4);
        if (next == 0xFFFFFFFEu) continue;
        for (uint32_t step = 0; step <= buckets; step++)
        {
            uint32_t key;
            uint64_t value;
            memcpy(&key, e, 4);
            memcpy(&value, e + 8, 8);
            memcpy(&next, e + 0x18, 4);
            /* a slot can be reached from two buckets if chains share slots: the row names the slot, dedupe offline */
            seen++;
            if (visit(vctx, b, i, key, value)) return seen;
            if (next == 0x7FFFFFFFu) break;
            i = next;
            if (rd(rctx, entries + (uint64_t)i * 32, e, sizeof e)) return -1;
        }
    }
    *stopped = b1;
    return seen;
}

/* the whole table, a bucket at a time up to `cap` keys (whole buckets) */
static inline int DsCapRtEach(DsCapRead rd, void* rctx, uint64_t entries, uint32_t buckets, uint32_t cap, DsCapKeyFn visit, void* vctx)
{
    uint32_t stopped = 0;
    return DsCapRtEachRange(rd, rctx, entries, buckets, 0, buckets, cap, visit, vctx, &stopped);
}

/* ---- 0.2.142 delta: the per-tick budgets of the other jobs, and the file's verdict -------------------------------- */
#define DS_CAP_TCAP1_SLOTS 32u      /* tcap phase 1: terrain-map slots a tick, and at most one record logged */
#define DS_CAP_RTALL_BUCKETS 512u   /* rtcheck all: buckets a tick */
#define DS_CAP_RTALL_ROWS 1024u     /* and rows a tick (whole buckets) */
#define DS_CAP_RTALL_MAX 65536u     /* rows in all */
#define DS_CAP_MAP_PER_TICK 4096u   /* missiondump: package-map slots a tick (16 reads of 4 KB) */

/* A file is OK only when no write failed, it closed cleanly, its size on disk equals the bytes written, and (want != 0)
 * those equal the size its format wants. on_disk ~0 = not read back. */
static inline int DsCapWriteOk(int write_failed, int closed, uint64_t written, uint64_t want, uint64_t on_disk)
{
    return !write_failed && closed && on_disk != ~0ull && on_disk == written && (!want || written == want);
}

#endif
