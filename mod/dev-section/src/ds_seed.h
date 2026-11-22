/* SEED probe (Backend proposal, read only): the mission seed and the level settings InitLevel builds from it, sampled
 * through a natural war-table launch (Ship -> PrepareMission -> Mission) to show who fills them and when.
 * Background (Code Research s.10 / s.11, the 0.1.4 crash): InitLevel 0xF71220 logs "Setting up level generation with
 * seed %s" with the string at LocalUser +0x164B8 (passed by 0xAB8900 from the hellpod launch 0xAD9206 and from
 * PrepareMission's enter), decodes it into level +0xF0 (0xE8 bytes: +0xF4, +0xFC), copies +0xF4 to +0x1D8 when
 * +0xFC != 0 (0xF71519) and then sets +0x2D8 from the table at +0x2D0 keyed by +0xFC (0xF7157E). Seed publish
 * 0x1350180 publishes Game +0xB0 instead when that inline string is non-empty. The tutorial auto-launch 0x1757B20
 * runs at Ship enter when [0x347CEB8] +0 == 2 and +0x280 < 1 (0xAD9DFF).
 * Sample compare and log text; no HellForge calls here (offline tests link this file). */
#ifndef DS_SEED_H
#define DS_SEED_H

#include <stddef.h>
#include <stdint.h>

#define DS_SEED_TEXT 0x200u   /* bytes of LocalUser +0x164B8 read (its vec follows at +0x210) */
#define DS_SEED_OVR 0x40u     /* bytes of Game +0xB0 read (the override's size is unknown) */
#define DS_SEED_HEAD 32u      /* characters shown in the sample line */

typedef struct DsSeedSample
{
    uint32_t state;
    /* the seed text: -1 not read, else its length within the bytes read (DS_SEED_TEXT = no terminator found) */
    int seed_len;
    char seed[DS_SEED_TEXT + 1];
    int ovr_len;               /* Game +0xB0, as seed_len */
    char ovr[DS_SEED_OVR + 1];
    int level_read;            /* Game +0xAE288 non-zero and its fields read */
    uint32_t f4, fc;           /* level +0xF4, +0xFC (the decoded descriptor) */
    uint64_t d1d8;             /* level +0x1D8 (copied from +0xF4 at 0xF7152B) */
    uint64_t table;            /* level +0x2D0 */
    int table_count;           /* [+0x2D0] +0xB0 (u32), -1 not read */
    uint64_t entry;            /* level +0x2D8 */
    int entry_read;            /* the entry's fields read */
    uint64_t entry_0, entry_8; /* [+0x2D8] +0, +8 */
    uint32_t entry_2d0;        /* [+0x2D8] +0x2D0 (what 0xF718FD reads) */
    int cutscene;              /* [game.dll+0x346D530] +0x1910, -1 not read */
    int tut_state, tut_280;    /* [game.dll+0x347CEB8] +0 and +0x280 (u32), -1 not read */
    int requested, destination; /* LocalUser +0x166D8 / +0x166DC, -1 not read */
} DsSeedSample;

/* Any logged field differs (the seed by its full text). */
int DsSeedChanged(const DsSeedSample* a, const DsSeedSample* b);
/* The seed text changed (full text compared). */
int DsSeedTextChanged(const DsSeedSample* a, const DsSeedSample* b);
/* "SEED (state 3): seed 0 \"\"; override 0 \"\"; level +f4=0 +fc=0 +1d8=0 +2d0=0x... (count 12) +2d8=0x0;
 * cutscene 0; tutorial 2/1; d8=1 dc=2" (the seed shows its first 32 characters, "..." when longer; "?" unread). */
void DsSeedLine(const DsSeedSample* s, char* out, size_t size);
/* Printable copy of up to max characters of text (non-printing bytes as '.'), "..." appended when cut. */
void DsSeedShow(const char* text, int len, unsigned max, char* out, size_t size);

#endif
