/* ds_we_hash.h (0.2.153w7g): the engine's name hash, MurmurHash64A (helldivers2.exe 0x5D5840: the constant
 * 0xC6A4A7935BD1E995, r = 47; the shading environment's variable ids are its seed-0 value >> 32, Code Research 10.1).
 * Test vector: "unit" -> 0xE0A48D0BE9A7453F (the unit resource type). */
#ifndef DS_WE_HASH_H
#define DS_WE_HASH_H
#include <stdint.h>
#include <string.h>

static inline uint64_t DsMurmur64(const void* key, size_t len, uint64_t seed)
{
    const uint64_t m = 0xC6A4A7935BD1E995ULL;
    const int r = 47;
    const uint8_t* p = (const uint8_t*)key;
    uint64_t h = seed ^ (len * m);
    for (size_t i = 0; i < len / 8; i++, p += 8)
    {
        uint64_t k;
        memcpy(&k, p, 8);
        k *= m;
        k ^= k >> r;
        k *= m;
        h ^= k;
        h *= m;
    }
    size_t rest = len & 7;
    if (rest)
    {
        for (size_t i = rest; i-- > 0;) h ^= (uint64_t)p[i] << (8 * i);
        h *= m;
    }
    h ^= h >> r;
    h *= m;
    h ^= h >> r;
    return h;
}

static inline uint32_t DsWeId32(const char* name) { return (uint32_t)(DsMurmur64(name, strlen(name), 0) >> 32); }

#endif
