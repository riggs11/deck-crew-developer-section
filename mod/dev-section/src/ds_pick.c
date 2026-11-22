/* Pick probe: lookup, compare and log text. No HellForge calls here (see ds_pick.h). */
#include <stdio.h>
#include <string.h>
#include "ds_pick.h"

static uint32_t U32At(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }

int32_t DsPickFind(const uint8_t* list, size_t bytes, uint32_t count, uint32_t key_a, uint32_t key_b)
{
    if (!list || count > DS_PICK_MAX_RECORDS || (size_t)count * DS_PICK_STRIDE > bytes) return -1;
    for (uint32_t i = 0; i < count; i++)
    {
        const uint8_t* r = list + (size_t)i * DS_PICK_STRIDE;
        if (U32At(r + DS_PICK_KEY_A) == key_a && U32At(r + DS_PICK_KEY_B) == key_b) return (int32_t)i;
    }
    return -1;
}

uint32_t DsPickRow(const uint8_t* list, size_t bytes, int32_t index)
{
    if (!list || index < 0 || ((size_t)index + 1) * DS_PICK_STRIDE > bytes) return 0xFFFFFFFFu;
    return U32At(list + (size_t)index * DS_PICK_STRIDE + DS_PICK_ROW);
}

int DsPickChanged(const DsPickSample* a, const DsPickSample* b)
{
    if (a->pick_read != b->pick_read || a->count_read != b->count_read || a->record_read != b->record_read
        || a->dest_read != b->dest_read || a->cut_read != b->cut_read)
        return 1;
    if (a->pick_read && (a->pick != b->pick || a->key_a != b->key_a || a->key_b != b->key_b)) return 1;
    if (a->count_read && a->count != b->count) return 1;
    if (a->record_read && (a->index != b->index || a->row != b->row)) return 1;
    if (a->dest_read && (a->dest != b->dest || a->dest2 != b->dest2)) return 1;
    return a->cut_read && a->cutscene != b->cutscene;
}

void DsPickLine(const DsPickSample* s, char* out, size_t size)
{
    char pick[48], count[16], record[32], dest[32], cut[16];
    if (s->pick_read) snprintf(pick, sizeof pick, "%d keys=0x%x/0x%x", s->pick, s->key_a, s->key_b);
    else snprintf(pick, sizeof pick, "? keys=?");
    if (s->count_read) snprintf(count, sizeof count, "%u", s->count);
    else snprintf(count, sizeof count, "?");
    if (!s->record_read) snprintf(record, sizeof record, "? row=?");
    else if (s->index < 0) snprintf(record, sizeof record, "- row=-");
    else snprintf(record, sizeof record, "%d row=%u%s", s->index, s->row, s->row < DS_PICK_ROWS ? "" : "(bad)");
    if (s->dest_read) snprintf(dest, sizeof dest, "%u/%u", s->dest, s->dest2);
    else snprintf(dest, sizeof dest, "?");
    if (s->cut_read) snprintf(cut, sizeof cut, "%u", s->cutscene);
    else snprintf(cut, sizeof cut, "?");
    snprintf(out, size, "pick sel=%s count=%s record=%s dest=%s cut=%s", pick, count, record, dest, cut);
}
