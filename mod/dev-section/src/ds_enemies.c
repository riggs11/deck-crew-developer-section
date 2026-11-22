#include <stdio.h>
#include <string.h>
#include "ds_enemies.h"

uint64_t DsRosterRecord(uint32_t roster, uint32_t row) { return ((uint64_t)roster << 16) | (row & 0xFFFFu); }

void DsRosterLine(const DsRosterResult* r, char* out, size_t size)
{
    if (!r->weights)
        snprintf(out, size, "ENEMIES refused: %u roster rows found, no weight could be set (%s)", r->rows,
            r->why[0] ? r->why : "no reason given");
    else if (r->refused)
        snprintf(out, size, "ENEMIES off (rosters): %u rows, %u weights 0, %u level-11 weights 0; %u refused (first: %s)",
            r->rows, r->weights, r->level11, r->refused, r->why[0] ? r->why : "no reason given");
    else
        snprintf(out, size, "ENEMIES off (rosters): %u rows, %u weights 0, %u level-11 weights 0", r->rows, r->weights,
            r->level11);
}

void DsTallyReset(DsSpawnTally* t) { memset(t, 0, sizeof *t); }

void DsTallyAdd(DsSpawnTally* t, uint64_t resource, int authority)
{
    t->total++;
    if (authority) t->authority++;
    for (uint32_t i = 0; i < t->kinds; i++)
        if (t->resource[i] == resource) { t->count[i]++; return; }
    if (t->kinds == DS_TALLY_KINDS) { t->untracked++; return; }
    t->resource[t->kinds] = resource;
    t->count[t->kinds++] = 1;
}

int DsTallyRank(const DsSpawnTally* t, uint32_t n)
{
    if (n >= t->kinds) return -1;
    /* the kind that has exactly n kinds ranked before it: larger count, or the same count seen earlier */
    for (uint32_t i = 0; i < t->kinds; i++)
    {
        uint32_t before = 0;
        for (uint32_t j = 0; j < t->kinds; j++)
            if (t->count[j] > t->count[i] || (t->count[j] == t->count[i] && j < i)) before++;
        if (before == n) return (int)i;
    }
    return -1;
}

void DsTallyLine(const DsSpawnTally* t, float seconds, char* out, size_t size)
{
    snprintf(out, size, "ENEMIES seen in the first %.0f s: %u spawns (%u simulated here) of %u kinds%s%s", seconds,
        t->total, t->authority, t->kinds, t->untracked ? ", more kinds not listed" : "",
        t->total ? " (every kind: map props, markers, pickups too; enemies: ENEMIES check)" : "");
}
