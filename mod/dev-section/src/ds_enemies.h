/* enemies_off: which spawn-director roster rows to zero, the spawn tally of a mission's first 60 s, and the log lines.
 * No HellForge calls here (offline tests link this file); main.c does the set_live / get_live calls. */
#ifndef DS_ENEMIES_H
#define DS_ENEMIES_H

#include <stddef.h>
#include <stdint.h>

/* The rosters as HellForge's stats schema numbers them (HellForge.Core.dll, build 25480438): 0 terminids (45 rows),
 * 1 illuminate (46), 2 automatons (61), 3 "alternate_668" (12, faction unknown), 4 "alternate_670" (27: super_earth
 * and unknown rows). enemies_off zeroes rosters 0..3 and leaves 4 (Super Earth's side). Rows are dense from 0. */
#define DS_ROSTER_FIRST 0u
#define DS_ROSTER_LAST 3u
#define DS_ROSTER_ROWS_MAX 256u /* a roster's rows are read until the first that does not exist */
#define DS_ROSTER_WEIGHTS 10u   /* difficulty 1..10; level 11 is its own table */

/* The EnemyRoster / EnemyRosterLevel11 row id of a roster row: (roster << 16) | row. */
uint64_t DsRosterRecord(uint32_t roster, uint32_t row);

/* What one pass over the rosters did. */
typedef struct DsRosterResult
{
    uint32_t rows;      /* rows found (get_live read weight 1) */
    uint32_t weights;   /* weights set to 0 */
    uint32_t level11;   /* level-11 weights set to 0 (only with a difficulty-11 mod) */
    uint32_t refused;   /* set_live refusals */
    char why[120];      /* the first refusal's reason (last_log) */
} DsRosterResult;

/* "ENEMIES off (rosters): ..." / "ENEMIES refused: ..." for a pass that found rows. */
void DsRosterLine(const DsRosterResult* r, char* out, size_t size);

/* The spawns of a mission's first 60 s, by entity resource. No faction filter: the SDK has no documented
 * entity -> faction lookup (FactionManager's index map at +0x12050 has no layout), so every spawn counts and the
 * resources name what they were (hd2.py find <id>, hellforge_content.h). */
#define DS_SPAWN_WINDOW 60.0f
#define DS_TALLY_KINDS 32u
typedef struct DsSpawnTally
{
    uint64_t resource[DS_TALLY_KINDS];
    uint32_t count[DS_TALLY_KINDS];
    uint32_t kinds;      /* distinct resources kept */
    uint32_t total;      /* every spawn */
    uint32_t authority;  /* spawns this machine simulates */
    uint32_t untracked;  /* spawns of resources past DS_TALLY_KINDS */
} DsSpawnTally;

void DsTallyReset(DsSpawnTally* t);
void DsTallyAdd(DsSpawnTally* t, uint64_t resource, int authority);
/* The index of the kind with the n-th largest count (0 the largest; ties keep first-seen order), or -1. */
int DsTallyRank(const DsSpawnTally* t, uint32_t n);
/* "ENEMIES seen in the first 60 s: ..." (seconds: how long the window ran, < 60 when the mission ended first). */
void DsTallyLine(const DsSpawnTally* t, float seconds, char* out, size_t size);

#endif
