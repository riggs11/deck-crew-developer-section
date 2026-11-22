/* Read-backs (Backend proposal): a part logs OK only when the game's own state agrees with what it asked for.
 * Verdicts, map slots and log text; no HellForge calls here (offline tests link this file). */
#ifndef DS_READBACK_H
#define DS_READBACK_H

#include <stddef.h>
#include <stdint.h>

#define DS_RB_FLOOR_NEAR 1.5f      /* m: an item counts as placed within this of where it was asked for */
#define DS_RB_TIMER_STILL 0.05f    /* s: the countdown may move this much over the check window and count as still */
#define DS_RB_TIMER_WINDOW 10.0f   /* s between the two timer reads */
#define DS_RB_SAME_PLACE 3.0f      /* m: two position sources agree */

/* What the floor check found for one spawned entity. */
typedef struct DsRbFloorFound
{
    int descriptor;        /* EntityDescriptor answered (the entity exists in this world) */
    uint64_t resource;     /* descriptor +0 */
    uint32_t unit;         /* descriptor +0xC (0 or 0xFFFFFFFF: no unit) */
    int has_pos;           /* its unit's world matrix was read */
    float pos[3];
    int spawn_event;       /* HF_ON_SPAWN named this entity */
} DsRbFloorFound;

/* OK (1) when the entity exists, is the resource asked for, has a unit and sits within DS_RB_FLOOR_NEAR of want. */
int DsRbFloorVerdict(const DsRbFloorFound* f, uint64_t want_resource, const float want[3], float* distance,
                     const char** why);
/* "FLOOR check (<t> s): <name> entity N: resource ok, unit U, at (x, y, z) 0.12 m from asked, spawn event yes -> OK"
 * or "... -> FAIL (<why>)". */
void DsRbFloorLine(const char* name, uint32_t entity, float t, const DsRbFloorFound* f, int ok, float distance,
                   const char* why, char* out, size_t size);

/* OK when the countdown moved less than DS_RB_TIMER_STILL and the pause byte is 1. */
int DsRbTimerVerdict(float left0, float left1, uint8_t paused, const char** why);
/* OK when health did not go down across a cancelled hit. */
int DsRbGodVerdict(int32_t before, int32_t after);

/* The game's entity maps (HellForge event_polls.c EvpHash): slot i of key's probe, (key * multiplier + i) % capacity
 * in 32-bit arithmetic as the game does. capacity 0 -> 0. */
uint32_t DsRbMapSlot(uint32_t key, uint32_t multiplier, uint32_t capacity, uint32_t i);
/* Faction mask meaning (engine-facts "Health": bit 0 the Helldivers' side, 0xE hostile; vehicles 0). */
int DsRbHostile(uint32_t mask);

float DsRbDistance(const float a[3], const float b[3]);

#endif
