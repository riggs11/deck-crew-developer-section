#include <string.h>
#include "ds_picker_slots.h"

static uint32_t g_types[DS_SLOTS];
static int g_refuse;

static int StubReady(void* ctx, const char** why)
{
    (void)ctx;
    if (why) *why = NULL;
    return 1;
}

static uint32_t StubGet(void* ctx, int slot)
{
    (void)ctx;
    return slot >= 0 && slot < DS_SLOTS ? g_types[slot] : DS_SLOT_EMPTY;
}

static DsSlotResult StubSet(void* ctx, int slot, uint32_t type, const char** why)
{
    (void)ctx;
    if (slot < 0 || slot >= DS_SLOTS) { if (why) *why = "no such slot"; return DS_SLOT_REFUSED; }
    if (g_refuse) { if (why) *why = "stub set to refuse"; return DS_SLOT_REFUSED; }
    g_types[slot] = type;
    if (why) *why = NULL;
    return DS_SLOT_SET;
}

static const DsSlotApi kStub = {NULL, StubReady, StubGet, StubSet};

const DsSlotApi* DsSlotsStub(void) { return &kStub; }

void DsSlotsStubReset(const uint32_t types[DS_SLOTS], int refuse)
{
    if (types) memcpy(g_types, types, sizeof g_types);
    else memset(g_types, 0, sizeof g_types);
    g_refuse = refuse;
}

const char* DsSlotResultText(DsSlotResult r)
{
    switch (r)
    {
    case DS_SLOT_SET: return "set";
    case DS_SLOT_REFUSED: return "refused";
    case DS_SLOT_MISMATCH: return "read back different";
    default: return "no slot access";
    }
}
