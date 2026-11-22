#include <stdio.h>
#include <string.h>
#include "ds_strat.h"

int DsStratFreed(const DsStratResult* r) { return r->cooldown && (r->uses || r->pool_kept); }

int DsStratSetsUses(uint32_t linked_type) { return linked_type != DS_STRAT_POOL_EAGLE_REARM; }

void DsStratLine(const DsStratResult* r, char* out, size_t size)
{
    if (!DsStratFreed(r))
        snprintf(out, size, "STRAT refused: %u stratagem rows found, cooldown %u / uses %u set (%s)", r->rows,
            r->cooldown, r->uses, r->why[0] ? r->why : "no reason given");
    else
        snprintf(out, size, "STRAT free: %u rows (all, %u of mods), cooldown=%.1f, uses=unlimited on %u (%u Eagle rows "
            "kept), %u refused%s%s%s", r->rows, r->mod_rows, (double)DS_STRAT_COOLDOWN, r->uses, r->pool_kept,
            r->refused, r->refused ? " (first: " : "", r->refused ? (r->why[0] ? r->why : "no reason given") : "",
            r->refused ? ")" : "");
}

static uint32_t FloatBits(float f)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    return u;
}

static int FindWord(const uint32_t* slot, uint32_t words, uint32_t value)
{
    for (uint32_t i = 0; slot && i < words; i++)
        if (slot[i] == value) return (int)i;
    return -1;
}

void DsStratCheckSlot(const DsStratRow* row, const uint32_t* slot, uint32_t words, DsStratCheck* out)
{
    memset(out, 0, sizeof *out);
    out->cd_want_at = out->cd_base_at = out->uses_want_at = out->uses_base_at = -1;
    if (!row->read) { out->verdict = DS_CHECK_FAIL; out->why = "row not readable"; return; }
    /* 0.2.136 (lead): a row whose cooldown is already shorter than ours comes from the HellForge editor's saved values
     * (the Little Bird's 0.0, kept on purpose): accepted as editor-owned, its own cooldown looked for in the slot */
    int owned = row->cooldown_now >= 0.0f && row->cooldown_now < DS_STRAT_COOLDOWN;
    if (row->cooldown_now != DS_STRAT_COOLDOWN && !owned) { out->verdict = DS_CHECK_FAIL; out->why = "row cooldown is not ours"; return; }
    int sets_uses = DsStratSetsUses(row->linked_type);
    if (sets_uses && row->uses_now != DS_STRAT_USES_UNLIMITED)
    {
        out->verdict = DS_CHECK_FAIL;
        out->why = "row uses are not unlimited";
        return;
    }
    uint32_t want_cd = FloatBits(owned ? row->cooldown_now : DS_STRAT_COOLDOWN), base_cd = FloatBits(row->cooldown_base);
    out->cd_want_at = FindWord(slot, words, want_cd);
    if (base_cd != want_cd) out->cd_base_at = FindWord(slot, words, base_cd);
    if (sets_uses)
    {
        out->uses_want_at = FindWord(slot, words, DS_STRAT_USES_UNLIMITED);
        if (row->uses_base != DS_STRAT_USES_UNLIMITED) out->uses_base_at = FindWord(slot, words, row->uses_base);
    }
    if (!slot) { out->verdict = DS_CHECK_OK; out->why = "row ours; slot not readable"; return; }
    if (out->cd_base_at >= 0 && out->cd_want_at < 0)
    {
        out->verdict = DS_CHECK_SUSPECT;
        out->why = "slot holds the old cooldown";
        return;
    }
    if (out->uses_base_at >= 0 && out->uses_want_at < 0)
    {
        out->verdict = DS_CHECK_SUSPECT;
        out->why = "slot holds the old uses";
        return;
    }
    out->verdict = DS_CHECK_OK;
    if (owned) out->why = sets_uses ? "editor-owned cooldown, uses ours" : "editor-owned cooldown (Eagle: uses per rearm kept)";
    else out->why = sets_uses ? "row ours" : "row ours (Eagle: uses per rearm kept)";
}

static void UsesText(uint32_t uses, char* out, size_t size)
{
    if (uses == DS_STRAT_USES_UNLIMITED) snprintf(out, size, "unlimited");
    else snprintf(out, size, "%u", uses);
}

void DsStratCheckLine(const DsStratRow* row, const DsStratCheck* c, uint32_t slot, char* out, size_t size)
{
    static const char* const kVerdict[] = {"OK", "SUSPECT", "FAIL"};
    char now[16], base[16], at[4][8], where[96] = "";
    UsesText(row->uses_now, now, sizeof now);
    UsesText(row->uses_base, base, sizeof base);
    const int found[4] = {c->cd_want_at, c->cd_base_at, c->uses_want_at, c->uses_base_at};
    for (int i = 0; i < 4; i++)
        if (found[i] < 0) snprintf(at[i], sizeof at[i], "-");
        else snprintf(at[i], sizeof at[i], "+0x%X", (unsigned)found[i] * 4u);
    if (found[0] >= 0 || found[1] >= 0 || found[2] >= 0 || found[3] >= 0)
        snprintf(where, sizeof where, "; in slot: cooldown ours %s old %s, uses ours %s old %s", at[0], at[1], at[2],
            at[3]);
    snprintf(out, size, "STRAT check: type %u slot %u cooldown=%.1f (base %.1f) uses=%s (base %s)%s -> %s (%s)", row->type,
        slot, (double)row->cooldown_now, (double)row->cooldown_base, now, base, where, kVerdict[c->verdict],
        c->why ? c->why : "");
}

int DsSlotDiff(const uint32_t* a, const uint32_t* b, uint32_t words, uint32_t from)
{
    for (uint32_t i = from; i < words; i++)
        if (a[i] != b[i]) return (int)i;
    return -1;
}
