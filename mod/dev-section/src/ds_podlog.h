/* PODLOG (Backend proposal, read only): on the ship, every entity spawned from the moment
 * a stratagem code matches until 5 s after its beacon activates, with its position each frame (capped), to see the
 * hellpod's start height and the frame the game dies in (run a9ac597b: Havok broad phase, 3.8 s after activation).
 * Window, tracking table and log text; no HellForge calls here (offline tests link this file). */
#ifndef DS_PODLOG_H
#define DS_PODLOG_H

#include <stddef.h>
#include <stdint.h>

#define DS_POD_AFTER 25.0f       /* s logged after the beacon activates */
#define DS_POD_NO_BEACON 15.0f   /* s after the code match with no activation: stop */
#define DS_POD_TRACK 12          /* entities followed */
#define DS_POD_LINES 2000u       /* position lines in all */
#define DS_POD_ENTITY_LINES 300u /* position lines per entity */
#define DS_POD_MOVED 0.25f      /* m: a position line only when it moved this much (or the first) */
#define DS_POD_FAR 20000.0f      /* m: coordinates past this are flagged */

typedef enum DsPodPhase { DS_POD_IDLE, DS_POD_ARMED, DS_POD_ACTIVE, DS_POD_DONE } DsPodPhase;

typedef struct DsPodEntity
{
    uint32_t entity;
    uint64_t resource;
    float spawned_at;            /* s since armed */
    int have_pos;
    float pos[3];
    unsigned lines;
} DsPodEntity;

typedef struct DsPodLog
{
    DsPodPhase phase;
    float clock;                 /* s since armed */
    float beacon_at;             /* s since armed when the beacon activated (-1 none) */
    float beacon[3];
    uint32_t chosen;
    DsPodEntity e[DS_POD_TRACK];
    int count;
    unsigned lines;
    unsigned dropped;            /* spawns past DS_POD_TRACK */
} DsPodLog;

void DsPodReset(DsPodLog* p);
/* The code matched (type != 0): arm when idle or done. 1 when it armed now. */
int DsPodArm(DsPodLog* p, uint32_t chosen);
/* The beacon activated (HF_ON_STRATAGEM) while armed: the 5 s count starts. */
void DsPodBeacon(DsPodLog* p, uint32_t type, const float pos[3]);
/* A spawn while armed / active: tracked (1), or dropped past the table (0), or ignored when idle / done (-1). */
int DsPodSpawn(DsPodLog* p, uint32_t entity, uint64_t resource);
/* Advance the clock; 1 when the window just closed (log the summary). */
int DsPodTick(DsPodLog* p, float dt);
/* Whether entity slot i's new position deserves a line (first, moved, or bad), within the caps. Updates the slot when
 * it does. bad: 1 NaN / infinite, 2 farther than DS_POD_FAR. */
int DsPodPosition(DsPodLog* p, int i, const float pos[3], int* bad);
/* "PODLOG +3.812 s entity 512 (583ecde0d7718126) at 0.4 14.5 1320.1, 799.9 m above the beacon" (+ " NaN" / " FAR") */
void DsPodLine(const DsPodLog* p, int i, int bad, char* out, size_t size);

#endif
