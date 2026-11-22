/* strat-slots: parse, plan, apply, verify and log text. No HellForge calls here (see ds_loadout.h). */
#include <stdio.h>
#include <string.h>
#include "ds_loadout.h"

static uint32_t U32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t U64(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }

int DsSlotsParse(const uint8_t* block, size_t size, DsSlots* out)
{
    memset(out, 0, sizeof *out);
    if (!block || size < DS_SL_BLOCK) return 0;
    out->count = U32(block + DS_SL_COUNT_AT);
    if (out->count > DS_SL_MAX) return 0;
    for (uint32_t i = 0; i < DS_SL_MAX; i++)
    {
        const uint8_t* slot = block + DS_SL_SLOTS_AT + i * DS_SL_SLOT_SIZE;
        out->type[i] = U32(slot);
        out->cooldown[i] = U64(slot + DS_SL_COOLDOWN_AT);
        out->variant[i] = U32(block + DS_SL_VARIANT_AT + i * 4u);
    }
    return 1;
}

const char* DsSlotsRefuse(uint32_t type)
{
    if (!type) return "type 0 ends the matcher's slot scan";
    if (type > DS_SL_TYPE_MAX) return "not a stratagem type";
    if (type == 124u) return "the matcher skips the Reinforcement Beacon (124) in a solo game";
    if (type == 148u || type == 98u) return "a mission-only stratagem (Extract / Emergency Extraction Beacon)";
    return NULL;
}

int DsSlotsPlan(const DsSlots* now, uint32_t slot, uint32_t type, int append, DsSlotWrite* w, const char** why)
{
    *why = DsSlotsRefuse(type);
    if (*why) return 0;
    if (slot > now->count || (slot == now->count && !append))
    {
        *why = append ? "append only at the end (slot == count)" : "no such slot (replace only: slot < count)";
        return 0;
    }
    if (slot >= DS_SL_MAX) { *why = "the loadout has no room for another slot"; return 0; }
    for (uint32_t i = 0; i < now->count; i++)
        if (i != slot && now->type[i] == type) { *why = "the type is in another slot already (the matcher takes the first)"; return 0; }
    int n = 0;
    uint32_t at = DS_SL_SLOTS_AT + slot * DS_SL_SLOT_SIZE;
    w[n++] = (DsSlotWrite){at, 4, type};
    w[n++] = (DsSlotWrite){DS_SL_VARIANT_AT + slot * 4u, 4, 0};
    w[n++] = (DsSlotWrite){at + DS_SL_COOLDOWN_AT, 8, 0};
    if (slot == now->count) w[n++] = (DsSlotWrite){DS_SL_COUNT_AT, 4, now->count + 1u};
    return n;
}

void DsSlotsApply(uint8_t* block, size_t size, const DsSlotWrite* w, int n)
{
    for (int i = 0; i < n; i++)
        if ((size_t)w[i].at + w[i].size <= size) memcpy(block + w[i].at, &w[i].value, w[i].size);
}

int DsSlotsVerify(const DsSlots* before, const DsSlots* after, uint32_t slot, uint32_t type, const char** why)
{
    *why = NULL;
    if (slot >= after->count) { *why = "the slot is past the count: the matcher never reads it"; return 0; }
    for (uint32_t i = 0; i < slot; i++)
        if (!after->type[i]) { *why = "a type 0 before the slot ends the matcher's scan"; return 0; }
    if (after->type[slot] != type) { *why = "the slot does not hold the type"; return 0; }
    if (after->variant[slot] != 0) { *why = "the variant is not 0"; return 0; }
    if (after->cooldown[slot] != 0) { *why = "the cooldown end is not 0"; return 0; }
    uint32_t expect_count = slot == before->count ? before->count + 1u : before->count;
    if (after->count != expect_count) { *why = "the count changed unexpectedly"; return 0; }
    for (uint32_t i = 0; i < before->count; i++)
        if (i != slot && (after->type[i] != before->type[i] || after->variant[i] != before->variant[i]))
        {
            *why = "another slot changed";
            return 0;
        }
    return 1;
}

void DsSlotsLine(const DsSlots* s, char* out, size_t size)
{
    size_t at = 0;
    int n = snprintf(out, size, "SLOTS (%u):", s->count);
    if (n > 0) at = (size_t)n;
    uint32_t shown = s->count < DS_SL_MAX ? s->count : DS_SL_MAX;
    for (uint32_t i = 0; i < shown && at < size; i++)
        if ((n = snprintf(out + at, size - at, " %u", s->type[i])) > 0) at += (size_t)n;
    if (at < size && (n = snprintf(out + at, size - at, "; variants")) > 0) at += (size_t)n;
    for (uint32_t i = 0; i < shown && at < size; i++)
        if ((n = snprintf(out + at, size - at, " %u", s->variant[i])) > 0) at += (size_t)n;
}
