/* ds_envscan.h (0.2.153hl5, Backend; Code Research's hl2 note): the env components' key blocks as the resource stores them, n u32 keys then n
 * 16-byte values {u32 type, 0, value, 0} (vectors / strings: offsets); a block is found by its key signature. Pure functions (tests). */
#ifndef DS_ENVSCAN_H
#define DS_ENVSCAN_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Code Research's signatures: the ship's atmosphere component (12 keys, 48 B) and its exposure component (3 keys) */
static const uint32_t kDsEsAtmoKeys[12] = {0x214B0356u, 0xAF664C1Eu, 0x8E63DB56u, 0x2DDE1926u, 0x8C9866B1u, 0x42951E83u, 0x8C8790ECu, 0x44C65427u,
    0x74D0D89Au, 0x6D8E4CC2u, 0x81836BEBu, 0x31545B46u};
static const uint32_t kDsEsExpoKeys[3] = {0xA802F64Cu, 0x8E63DB56u, 0x31545B46u};
#define DS_ES_EXPOSURE_KEY 0xA802F64Cu

/* the offset of key i's value field in a block of n keys (from the block's first key) */
static inline size_t DsEsValueOff(int n, int i) { return 4u * (size_t)n + 16u * (size_t)i + 8u; }
/* the offset of key i's type field */
static inline size_t DsEsTypeOff(int n, int i) { return 4u * (size_t)n + 16u * (size_t)i; }

/* the next match of the n-key signature in buf[from .. len), or -1 */
static inline long long DsEsFind(const uint8_t* buf, size_t len, size_t from, const uint32_t* keys, int n)
{
    size_t sl = 4u * (size_t)n;
    if (len < sl) return -1;
    for (size_t i = from; i + sl <= len; i++)
        if (buf[i] == (uint8_t)keys[0] && !memcmp(buf + i, keys, sl)) return (long long)i;
    return -1;
}

/* the index of key in the block's key list, -1 none */
static inline int DsEsKeyIndex(const uint32_t* keys, int n, uint32_t key)
{
    for (int i = 0; i < n; i++) if (keys[i] == key) return i;
    return -1;
}
#endif
