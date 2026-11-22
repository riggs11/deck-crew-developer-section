/* The 4 loadout stratagem slots, as the stratagem picker uses them: a small interface Backend's slot code fills in
 * (Backend's StratSlotsApi(mod) in mod/proposals/backend/strat-slots/src/slots_glue.c implements it: ship, solo, read
 * back the code matcher's way). ds_picker_slots_stub.c (4 slots in memory) stands in for the offline test only. No
 * HellForge calls here. Game thread only: get and set touch the game. */
#ifndef DS_PICKER_SLOTS_H
#define DS_PICKER_SLOTS_H

#include <stdint.h>

#define DS_SLOTS 4
#define DS_SLOT_EMPTY 0u /* no stratagem in the slot (StratagemType 0 is not a stratagem) */

/* set's answer. */
typedef enum DsSlotResult
{
    DS_SLOT_SET,         /* written and read back equal */
    DS_SLOT_REFUSED,     /* the write was refused (the reason in why) */
    DS_SLOT_MISMATCH,    /* written, but the read-back holds something else */
    DS_SLOT_UNAVAILABLE  /* no slot API (not found on this build, not on the ship, ...) */
} DsSlotResult;

typedef struct DsSlotApi
{
    void* ctx;
    /* 1 when the slots can be read now (on the ship, the loadout record found), else 0 and why. */
    int (*ready)(void* ctx, const char** why);
    /* The StratagemType in slot 0..DS_SLOTS-1, DS_SLOT_EMPTY for none or unreadable. */
    uint32_t (*get)(void* ctx, int slot);
    /* Writes type into slot; Backend's code reads it back itself. why: a static text on refusal. */
    DsSlotResult (*set)(void* ctx, int slot, uint32_t type, const char** why);
} DsSlotApi;

/* The stand-in: 4 slots in memory (types 0 at start), every set accepted unless reset with refuse = 1. */
const DsSlotApi* DsSlotsStub(void);
void DsSlotsStubReset(const uint32_t types[DS_SLOTS], int refuse);

/* Text for a result (static). */
const char* DsSlotResultText(DsSlotResult r);

#endif
