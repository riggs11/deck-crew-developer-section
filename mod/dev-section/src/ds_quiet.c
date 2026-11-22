/* enemies_off from the difficulty rows: the edit list and log text. No HellForge calls here (see ds_quiet.h). */
#include <stdio.h>
#include "ds_quiet.h"

static const char* const kNames[DS_QUIET_FIELD_COUNT] = {"outposts", "encounter", "guards", "spawners",
    "patrol interval", "patrol cap"};

const char* DsQuietFieldName(DsQuietField f) { return (unsigned)f < DS_QUIET_FIELD_COUNT ? kNames[f] : "?"; }

size_t DsQuietEdits(DsQuietEdit* out, size_t cap)
{
    size_t n = 0;
#define DS_PUT(f, i, fl, v) do { if (n < cap) out[n] = (DsQuietEdit){(f), (i), (fl), (v)}; n++; } while (0)
    for (uint32_t i = 0; i < DS_QUIET_OUTPOST_SIZES; i++) DS_PUT(DS_QUIET_OUTPOSTS, i, 0, 0);
    DS_PUT(DS_QUIET_ENCOUNTER_POINTS, 0, 1, 0);
    DS_PUT(DS_QUIET_GUARDFORCE_POINTS, 0, 1, 0);
    DS_PUT(DS_QUIET_SPAWNER_COOLDOWN, 0, 1, DS_QUIET_NEVER);
    for (uint32_t i = 0; i < DS_QUIET_FACTIONS; i++) DS_PUT(DS_QUIET_PATROL_INTERVAL, i, 1, DS_QUIET_NEVER);
    for (uint32_t i = 0; i < DS_QUIET_FACTIONS; i++) DS_PUT(DS_QUIET_PATROL_CAP, i, 0, 0);
#undef DS_PUT
    return n;
}

void DsQuietLine(const DsQuietResult* r, char* out, size_t size)
{
    if (!r->levels) { snprintf(out, size, "ENEMIES quiet refused: no difficulty row readable"); return; }
    size_t at = (size_t)snprintf(out, size, "ENEMIES quiet: %u levels", r->levels);
    for (int f = 0; f < DS_QUIET_FIELD_COUNT && at < size; f++)
        at += (size_t)snprintf(out + at, size - at, ", %s %u/%u", kNames[f], r->set[f], r->set[f] + r->refused[f]);
}
