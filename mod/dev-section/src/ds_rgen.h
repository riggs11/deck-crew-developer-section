/* ds_rgen.h (Backend, rgen / 0.2.143; Code Research terrain-capture.md B4.5, VERIFIED from exe 25480438): the pure parts of
 * the `rgen` probe - the name hash, the allowlist, the read-only lookup in the engine's viewport-template map, and the
 * line parsing (tests/test_ds_rgen.c). No game calls here. */
#ifndef DS_RGEN_H
#define DS_RGEN_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Stingray's MurmurHash64A, seed 0 (the resource names' hash: riggs/dev_section/floor/ground_250 = 0x696BCD537CE777F8) */
static inline uint64_t DsRgMurmur64(const char* s)
{
    const uint64_t m = 0xC6A4A7935BD1E995ull;
    const int r = 47;
    size_t len = strlen(s);
    uint64_t h = 0 ^ (len * m);
    const unsigned char* p = (const unsigned char*)s;
    size_t n = len / 8;
    for (size_t i = 0; i < n; i++)
    {
        uint64_t k;
        memcpy(&k, p + i * 8, 8);
        k *= m;
        k ^= k >> r;
        k *= m;
        h ^= k;
        h *= m;
    }
    const unsigned char* tail = p + n * 8;
    switch (len & 7)
    {
    case 7: h ^= (uint64_t)tail[6] << 48; /* fall through */
    case 6: h ^= (uint64_t)tail[5] << 40; /* fall through */
    case 5: h ^= (uint64_t)tail[4] << 32; /* fall through */
    case 4: h ^= (uint64_t)tail[3] << 24; /* fall through */
    case 3: h ^= (uint64_t)tail[2] << 16; /* fall through */
    case 2: h ^= (uint64_t)tail[1] << 8;  /* fall through */
    case 1: h ^= (uint64_t)tail[0]; h *= m;
    default: break;
    }
    h ^= h >> r;
    h *= m;
    h ^= h >> r;
    return h;
}

/* the viewport template's IdString32: the name's murmur64, its high 32 bits (terrain_generator_clear = 0xDFB96A50) */
static inline uint32_t DsRgKey(const char* name) { return (uint32_t)(DsRgMurmur64(name) >> 32); }

/* `rgen run` only for the terrain_generator_* viewport templates (0.2.145: the lead widened it from terrain_generator_clear;
 * the same-tick key walk and the in-list destroy check stay) */
static inline int DsRgAllowed(const char* name)
{
    static const char prefix[] = "terrain_generator_";
    return strlen(name) > sizeof prefix - 1 && !strncmp(name, prefix, sizeof prefix - 1);
}

/* The viewport-template map ([EngineCore+0x338]+0x1908): entries of 24 bytes (+0x00 key u32, +0x08 the template pointer, +0x10 next u32: 0xFFFFFFFE an
 * empty slot, 0x7FFFFFFF the chain's end), walked from i = key % buckets with reads only - NEVER the game's 0x119FA0 /
 * 0x1008B0, which insert a missing name and then read through null (a crash). 1 found (*def), 0 absent, -1 unreadable
 * or no end within `buckets` links. */
typedef int (*DsRgRead)(void* ctx, uint64_t at, void* out, size_t n);
#define DS_RG_EMPTY 0xFFFFFFFEu
#define DS_RG_END 0x7FFFFFFFu
#define DS_RG_ENTRY 24u
static inline int DsRgFind(DsRgRead rd, void* ctx, uint64_t entries, uint32_t count, uint32_t buckets, uint32_t key, uint64_t* def)
{
    uint8_t e[DS_RG_ENTRY];
    uint32_t next, k;
    *def = 0;
    if (!count || !buckets) return 0;
    if (!entries) return -1;
    uint32_t i = key % buckets;
    if (rd(ctx, entries + (uint64_t)i * DS_RG_ENTRY, e, sizeof e)) return -1;
    memcpy(&next, e + 0x10, 4);
    if (next == DS_RG_EMPTY) return 0;
    for (uint32_t step = 0; step <= buckets; step++)
    {
        memcpy(&k, e, 4);
        memcpy(&next, e + 0x10, 4);
        if (k == key) { memcpy(def, e + 8, 8); return 1; }
        if (next == DS_RG_END) return 0;
        i = next;
        if (rd(ctx, entries + (uint64_t)i * DS_RG_ENTRY, e, sizeof e)) return -1;
    }
    return -1;
}

/* 0.2.143 (Tester B2): the map's +0x20 / +0x24 words. 0x119FA0 (which CreateViewport reaches) takes another path
 * unless +0x20 == 0 and +0x24 == 0xFFFFFFFF, and DsRgFind models only the plain one: run only in that state. */
static inline int DsRgPlain(uint32_t w20, uint32_t w24) { return w20 == 0 && w24 == 0xFFFFFFFFu; }

/* 0.2.143 (Tester B1): is the viewport in the world's list (u64 array [world+0x2308F8] of `count` pointers, read with
 * `rd`)? WorldDestroyViewport assumes it is: one not there makes it read past the array and write a swap into it. 1 there,
 * 0 not, -1 unreadable (a count past 4096 too). Only 1 lets a destroy call through. */
#define DS_RG_LIST_MAX 4096u
static inline int DsRgInList(DsRgRead rd, void* ctx, uint64_t array, uint32_t count, uint64_t viewport)
{
    uint64_t chunk[64];
    if (!viewport) return 0;
    if (count > DS_RG_LIST_MAX) return -1;
    if (count && !array) return -1;
    for (uint32_t at = 0; at < count; at += 64)
    {
        uint32_t n = count - at < 64 ? count - at : 64;
        if (rd(ctx, array + (uint64_t)at * 8, chunk, (size_t)n * 8)) return -1;
        for (uint32_t i = 0; i < n; i++)
            if (chunk[i] == viewport) return 1;
    }
    return 0;
}

/* 0.2.144 (Code Research, VERIFIED from 0x119FA0..0x11A148; the Tester withdrew B2): CreateViewport's lookup of the key
 * neither inserts nor crashes when, in the same game-thread tick, the key is found down its bucket's chain with a non-null
 * value. +0x20 (the unused overflow slots) and +0x24 (the free-list head) only place a NEW node: they do not enter it. ""
 * when the run may go, else why not. */
static inline const char* DsRgRunGuard(int found, uint64_t value, uint32_t w20, uint32_t w24)
{
    (void)w20;
    (void)w24;
    if (found != 1) return found == 0 ? "the template is not in the map (CreateViewport would insert it and crash)" : "the map is unreadable";
    if (!value) return "the template's value is null";
    return "";
}

/* "check <name>" 1, "run <name>" 2, "free" 3; 0 bad (and *why). name: 1..63 of [a-z0-9_] (the generators' names). */
#define DS_RG_NAME_MAX 63
static inline int DsRgParse(const char* args, char name[DS_RG_NAME_MAX + 1], const char** why)
{
    char w0[8] = "", w1[80] = "", w2[8] = "";
    int n = sscanf(args, "%7s %79s %7s", w0, w1, w2);
    *why = "rgen check <name> | rgen run <name> | rgen free";
    name[0] = 0;
    if (n == 1 && !strcmp(w0, "free")) return 3;
    if (n != 2 || (strcmp(w0, "check") && strcmp(w0, "run"))) return 0;
    size_t len = strlen(w1);
    *why = "the name must be 1..63 of a-z, 0-9 and '_'";
    if (!len || len > DS_RG_NAME_MAX) return 0;
    for (size_t i = 0; i < len; i++)
        if (!((w1[i] >= 'a' && w1[i] <= 'z') || (w1[i] >= '0' && w1[i] <= '9') || w1[i] == '_')) return 0;
    memcpy(name, w1, len + 1);
    *why = "";
    return strcmp(w0, "check") ? 2 : 1;
}

#endif
