/* SEED probe: compare and log text. No HellForge calls here (see ds_seed.h). */
#include <stdio.h>
#include <string.h>
#include "ds_seed.h"

int DsSeedTextChanged(const DsSeedSample* a, const DsSeedSample* b)
{
    if (a->seed_len != b->seed_len) return 1;
    return a->seed_len > 0 && memcmp(a->seed, b->seed, (size_t)a->seed_len) != 0;
}

static int OvrChanged(const DsSeedSample* a, const DsSeedSample* b)
{
    if (a->ovr_len != b->ovr_len) return 1;
    return a->ovr_len > 0 && memcmp(a->ovr, b->ovr, (size_t)a->ovr_len) != 0;
}

int DsSeedChanged(const DsSeedSample* a, const DsSeedSample* b)
{
    if (a->state != b->state || DsSeedTextChanged(a, b) || OvrChanged(a, b) || a->level_read != b->level_read) return 1;
    if (a->level_read && (a->f4 != b->f4 || a->fc != b->fc || a->d1d8 != b->d1d8 || a->table != b->table
        || a->table_count != b->table_count || a->entry != b->entry || a->entry_read != b->entry_read)) return 1;
    if (a->level_read && a->entry_read
        && (a->entry_0 != b->entry_0 || a->entry_8 != b->entry_8 || a->entry_2d0 != b->entry_2d0)) return 1;
    return a->cutscene != b->cutscene || a->tut_state != b->tut_state || a->tut_280 != b->tut_280
        || a->requested != b->requested || a->destination != b->destination;
}

void DsSeedShow(const char* text, int len, unsigned max, char* out, size_t size)
{
    if (!size) return;
    if (len < 0) { snprintf(out, size, "?"); return; }
    size_t at = 0;
    for (int i = 0; i < len && (unsigned)i < max && at + 1 < size; i++)
    {
        unsigned char c = (unsigned char)text[i];
        out[at++] = c >= 0x20 && c < 0x7F && c != '"' ? (char)c : '.';
    }
    out[at] = 0;
    if ((unsigned)len > max && at + 3 < size) memcpy(out + at, "...", 4);
}

static void Num(char* out, size_t size, int v)
{
    if (v < 0) snprintf(out, size, "?");
    else snprintf(out, size, "%d", v);
}

void DsSeedLine(const DsSeedSample* s, char* out, size_t size)
{
    char seed[DS_SEED_HEAD + 8], ovr[DS_SEED_HEAD + 8], sl[16], ol[16], level[256], cu[16], ts[16], t2[16], d8[16],
        dc[16];
    DsSeedShow(s->seed, s->seed_len, DS_SEED_HEAD, seed, sizeof seed);
    DsSeedShow(s->ovr, s->ovr_len, DS_SEED_HEAD, ovr, sizeof ovr);
    Num(sl, sizeof sl, s->seed_len); Num(ol, sizeof ol, s->ovr_len); Num(cu, sizeof cu, s->cutscene);
    Num(ts, sizeof ts, s->tut_state); Num(t2, sizeof t2, s->tut_280); Num(d8, sizeof d8, s->requested);
    Num(dc, sizeof dc, s->destination);
    if (!s->level_read) snprintf(level, sizeof level, "level ?");
    else
    {
        char count[16], entry[96];
        Num(count, sizeof count, s->table_count);
        if (s->entry_read)
            snprintf(entry, sizeof entry, " (+0=0x%llx +8=0x%llx +2d0=%u)", (unsigned long long)s->entry_0,
                (unsigned long long)s->entry_8, s->entry_2d0);
        else entry[0] = 0;
        snprintf(level, sizeof level, "level +f4=%u +fc=%u +1d8=%llu +2d0=0x%llx (count %s) +2d8=0x%llx%s", s->f4, s->fc,
            (unsigned long long)s->d1d8, (unsigned long long)s->table, count, (unsigned long long)s->entry, entry);
    }
    snprintf(out, size, "SEED (state %u): seed %s \"%s\"; override %s \"%s\"; %s; cutscene %s; tutorial %s/%s; d8=%s dc=%s",
        s->state, sl, seed, ol, ovr, level, cu, ts, t2, d8, dc);
}
