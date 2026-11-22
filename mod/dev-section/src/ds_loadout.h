/* strat-slots (Backend proposal): write a StratagemType into one of the local player's loadout stratagem slots on the
 * ship, the list the code matcher 0x66D8C0 reads, and prove it by reading it back. Pure C over a copy of the loadout
 * block (no HellForge calls; offline tests link this file). Offsets CODE-PROVEN in game.dll 25480438:
 *   loadout = PlayerHistory record + 0x38   (0x66D9F0 lea r15,[r9+0x38]; record = PH + i*0x1690, peer id at +0)
 *   slots   = loadout + 0x188 + i*0x30, type u32 at +0   (0x66DADC; the scan stops at the first type 0, 0x66DAE7)
 *   count   = loadout + 0x788 (u32)                     (0x66DAB6)
 *   variant = loadout + 0x78C + i*4 (u32)               (0x13649EE: the key StratagemPackages takes in r9)
 * See README.md for what is proven and what is a guess. */
#ifndef DS_LOADOUT_H
#define DS_LOADOUT_H

#include <stddef.h>
#include <stdint.h>

#define DS_SL_SLOTS_AT 0x188u
#define DS_SL_SLOT_SIZE 0x30u
#define DS_SL_COUNT_AT 0x788u
#define DS_SL_VARIANT_AT 0x78Cu
#define DS_SL_MAX 32u                 /* (0x788 - 0x188) / 0x30 */
#define DS_SL_BLOCK (DS_SL_VARIANT_AT + DS_SL_MAX * 4u) /* 0x80C bytes read from the loadout */
#define DS_SL_COOLDOWN_AT 0x18u       /* slot +0x18 u64: cooldown end (ship-strat round 5; GUESS for its meaning) */
#define DS_SL_TYPE_MAX 1173u          /* vanilla 1..149, mods' 150..1173 (ds_strat.h DS_STRAT_TYPE_LAST) */

typedef struct DsSlots
{
    uint32_t count;               /* loadout +0x788 */
    uint32_t type[DS_SL_MAX];     /* slot +0 */
    uint32_t variant[DS_SL_MAX];  /* +0x78C + i*4 */
    uint64_t cooldown[DS_SL_MAX]; /* slot +0x18 */
} DsSlots;

/* Parse a copy of the loadout block (at least DS_SL_BLOCK bytes). 0 when the count is over DS_SL_MAX. */
int DsSlotsParse(const uint8_t* block, size_t size, DsSlots* out);

/* Why a type cannot go in a slot (static text), or NULL when it may. CODE: 0 ends the matcher's scan; 124
 * (Reinforcement Beacon) is skipped by the matcher in a solo game (0x66DAED). Refused as mission-only (GUESS):
 * 148 Extract, 98 Emergency Extraction Beacon. */
const char* DsSlotsRefuse(uint32_t type);

/* One write into the loadout block: offset from the loadout, 4 or 8 bytes. */
typedef struct DsSlotWrite { uint32_t at; uint32_t size; uint64_t value; } DsSlotWrite;
#define DS_SL_WRITES_MAX 4

/* The writes that put `type` in slot `slot`: the type, variant 0 and cooldown end 0 (so a cooldown left by the old
 * stratagem does not block the new one); slot == count appends and also raises the count (append = 1 required).
 * Returns the number of writes, 0 refused (*why). */
int DsSlotsPlan(const DsSlots* now, uint32_t slot, uint32_t type, int append, DsSlotWrite* w, const char** why);

/* Apply the writes to a block copy (offline test, or the glue's dry run). */
void DsSlotsApply(uint8_t* block, size_t size, const DsSlotWrite* w, int n);

/* The read-back: 1 when `after` holds `type` in `slot` the way the matcher reads it (slot < count, no type 0 before
 * the count, variant 0, cooldown 0) and every other slot is as in `before`. *why on 0. */
int DsSlotsVerify(const DsSlots* before, const DsSlots* after, uint32_t slot, uint32_t type, const char** why);

/* "SLOTS (4): 117 92 4 27; variants 0 0 0 0" */
void DsSlotsLine(const DsSlots* s, char* out, size_t size);

#endif
