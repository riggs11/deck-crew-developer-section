/* 0.2.152d (the Tester's 0.2.152b B1): putting back a type record's floats (an enemy type's AI band / patrol speeds) that
 * outlive the world, through plain memory reads and writes only (the mod's unload runs on the loader thread: no game
 * call). A value is put back only while it still reads as what we wrote (expect; NULL: any readable value), so a record
 * the game has rewritten or freed is left alone. No HellForge calls here (tests/test_ds_knobs.c drives it with fake memory). */
#ifndef DS_KNOBS_H
#define DS_KNOBS_H
#include <stdint.h>
#include <string.h>

typedef struct DsKnobOps
{
    void* ctx;
    int (*rd)(void* ctx, uint64_t at, void* out, uint32_t bytes); /* 0 read */
    int (*wr)(void* ctx, uint64_t at, const void* in, uint32_t bytes); /* 0 written */
} DsKnobOps;

/* n floats at `at` back to old[]: 1 restored and read back, 0 skipped (unreadable, or no longer what we wrote), -1 the
 * write or its read-back failed */
static inline int DsKnobRestore(const DsKnobOps* o, uint64_t at, const float* expect, const float* old, int n)
{
    float now[8], back[8];
    if (n < 1 || n > 8 || !at || o->rd(o->ctx, at, now, (uint32_t)(4 * n))) return 0;
    if (expect && memcmp(now, expect, (size_t)(4 * n))) return 0;
    if (o->wr(o->ctx, at, old, (uint32_t)(4 * n)) || o->rd(o->ctx, at, back, (uint32_t)(4 * n)) || memcmp(back, old, (size_t)(4 * n))) return -1;
    return 1;
}
#endif
