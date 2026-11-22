/* enemies_off, second way (Backend proposal): a quiet map from the difficulty rows instead of the roster weights
 * HellForge refuses to zero. Which fields, to what, and the log text; no HellForge calls here (offline tests link it). */
#ifndef DS_QUIET_H
#define DS_QUIET_H

#include <stddef.h>
#include <stdint.h>

#define DS_QUIET_LEVEL_FIRST 1u
#define DS_QUIET_LEVEL_LAST 11u   /* 11 only answers when a mod added it (get_live reads nothing otherwise) */
#define DS_QUIET_OUTPOST_SIZES 20u
#define DS_QUIET_FACTIONS 3u      /* Terminids, Automatons, Illuminate */
#define DS_QUIET_NEVER 1000000.0f /* s: "never" for an interval or a cooldown (0 might mean "at once") */

typedef enum DsQuietField
{
    DS_QUIET_OUTPOSTS,          /* outposts[20] = 0          (+0x34, applies: next mission) */
    DS_QUIET_ENCOUNTER_POINTS,  /* encounter_points = 0      (+0xE4, now?: patrols, drops, breaches) */
    DS_QUIET_GUARDFORCE_POINTS, /* guardforce_points = 0     (+0xE8, now?: the map's guards) */
    DS_QUIET_SPAWNER_COOLDOWN,  /* spawner_cooldown = NEVER  (+0x104, now?: shared spawners' waves) */
    DS_QUIET_PATROL_INTERVAL,   /* patrol_interval[3] = NEVER (+0x2A0, now) */
    DS_QUIET_PATROL_CAP,        /* patrol_cap[3] = 0         (+0x2AC, now) */
    DS_QUIET_FIELD_COUNT
} DsQuietField;

typedef struct DsQuietEdit { DsQuietField field; uint32_t index; int is_float; double value; } DsQuietEdit;

/* The edits for one level, in order (outposts first: they decide the map's spawner structures). */
size_t DsQuietEdits(DsQuietEdit* out, size_t cap);
const char* DsQuietFieldName(DsQuietField f);

/* One pass over the levels. */
typedef struct DsQuietResult
{
    uint32_t levels;            /* levels whose row get_live could read */
    uint32_t set[DS_QUIET_FIELD_COUNT];     /* values set, per field */
    uint32_t refused[DS_QUIET_FIELD_COUNT]; /* values refused, per field */
} DsQuietResult;

/* "ENEMIES quiet: 10 levels, outposts 200/200, encounter 10/10, guards 10/10, spawners 10/10, patrol interval 30/30,
 * patrol cap 30/30" (set/asked); "ENEMIES quiet refused: no difficulty row readable" when levels is 0. */
void DsQuietLine(const DsQuietResult* r, char* out, size_t size);

#endif
