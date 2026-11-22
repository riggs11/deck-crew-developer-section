/* ship_posture (0.2.32): why crouch / prone leave the ship avatar upright, and the cure.
 * research/code/ship-anim.md s.8: 0x831CD0 (SetPosture's store) leaves before LocomotionManager 0x9CC540 when the
 * posture hash is not among the avatar's 8 posture records (E4, the strong guess), so no animation event is sent.
 * In the avatar's state machine the posture names are events, so the cure sends the posture's own hash through
 * TriggerAnimationEvent 0x808810 after the game's 0x831CD0, on the ship, for the local avatar.
 * No HellForge calls here (offline tests link this file); main.c reads game memory through a DsPostureRead. */
#ifndef DS_POSTURE_H
#define DS_POSTURE_H

#include <stddef.h>
#include <stdint.h>

#define DS_POSTURE_RECORDS 8
#define DS_POSTURE_RECORD_SIZE 0x22Cu /* +0 posture hash, +4 animation event, +0x1D0 a float (ship-anim.md s.8.2) */
#define DS_POSTURE_CALLS_LOGGED 40   /* 0x9CC540 calls logged per session on the ship */

/* Posture hashes (murmur32 of the names; ship-anim.md s.2, s.8.2). */
#define DS_POSTURE_BRIDGE 0x712947D6u
#define DS_POSTURE_STAND 0xF2F926ABu
#define DS_POSTURE_STAND_B 0x2E3F3C44u
#define DS_POSTURE_CROUCH 0xB65540ABu
#define DS_POSTURE_CROUCH_B 0xB013CA6Fu
#define DS_POSTURE_PRONE 0x13AEB16Bu
#define DS_POSTURE_FLYING 0x4F20D0A1u
#define DS_POSTURE_WORD1 0x92AA29EBu  /* word1 bit 31 in 0x831EB0; not an event of the avatar machine */

/* Reads n bytes at a game address into out: 0 done, non-zero failed (main.c: hf->read). */
typedef int (*DsPostureRead)(uintptr_t at, void* out, size_t n);

typedef struct DsPostureRecord
{
    uint32_t hash, event;
    float value; /* +0x1D0 */
} DsPostureRecord;

/* The posture's name ("crouch", "stand (b)", ...), or NULL for an unknown hash. */
const char* DsPostureName(uint32_t hash);
/* The animation event the cure sends for a posture hash (ship-anim.md s.8.3: crouch, prone and stand are events of the
 * avatar machine; the B variants map to crouch / stand). 0 = send nothing (bridge, flying, word1, unknown). */
uint32_t DsPostureEvent(uint32_t hash);

/* The game's open-addressing map probe, as 0x831CF3..0x831D5F and 0x9CC568..0x9CC5FE run it: pairs of (u32 key,
 * u32 value) at `pairs`, `cap` slots (a power of two), probe i = 0 .. cap-1 at (i + key * mult) & (cap - 1); a slot
 * whose key is `empty` ends the probe (found only when key == empty). Returns 1 and *value when found; 0 when not
 * found, cap is 0, or a read fails. */
int DsPostureMapFind(DsPostureRead read, uintptr_t pairs, uint32_t cap, uint32_t empty, uint32_t mult, uint32_t key,
                     uint32_t* value);

/* The 8 records at `table` (0x513C60's result). Returns how many were read (8, or fewer when a read fails). */
int DsPostureReadTable(DsPostureRead read, uintptr_t table, DsPostureRecord out[DS_POSTURE_RECORDS]);
/* The record index holding `hash`, or -1 (0x831CD0's E4 exit). */
int DsPostureIndexOf(const DsPostureRecord* records, int n, uint32_t hash);

typedef enum DsPostureAct
{
    DS_POSTURE_SEND,          /* send DsPostureEvent(hash) through 0x808810 */
    DS_POSTURE_SKIP_OFF,      /* ship_posture = 0 */
    DS_POSTURE_SKIP_STATE,    /* not on the ship (the game animates postures itself in a mission) */
    DS_POSTURE_SKIP_ENTITY,   /* not the local avatar */
    DS_POSTURE_SKIP_HASH,     /* no event for this hash (bridge, flying, unknown) */
    DS_POSTURE_SKIP_GAME,     /* the game reached 0x9CC540 during this call: it sent the record's own event */
    DS_POSTURE_SKIP_SAME,     /* the same event was the last one sent for this avatar */
} DsPostureAct;

/* What the cure does after one game call of 0x831CD0. loco_reached: 0x9CC540 was entered during that call (-1 when the
 * 0x9CC540 probe is not hooked: unknown, so the cure still sends). last_sent: the event sent last for this avatar (0
 * none). The order of the tests is the order of the reasons above. */
DsPostureAct DsPostureDecide(int enabled, int on_ship, int is_avatar, uint32_t hash, int loco_reached, uint32_t last_sent);
const char* DsPostureActText(DsPostureAct act);

/* "POSTURE loco #n: entity E index I from game.dll+0x..." (one 0x9CC540 call). */
void DsPostureCallLine(int n, uint32_t entity, uint32_t index, uint64_t ret_rva, char* out, size_t size);
/* "POSTURE rec k: hash 0x.. (name) event 0x.. value %.3f" (one record of the dump). */
void DsPostureRecordLine(int k, const DsPostureRecord* r, char* out, size_t size);
/* "POSTURE dump: crouch at record -1, prone at record -1, bridge at record 0 -> exit E4 (crouch / prone not in the
 * table)"; or "... -> crouch and prone are in the table (not E4)". n = the records read. */
void DsPostureE4Line(const DsPostureRecord* records, int n, char* out, size_t size);
#define DS_POSTURE_HAS_E4 1 /* 0.2.34: tests use DsPostureE4Line only when the header has it */
/* "POSTURE crouch: event 0xB65540AB sent -> entity E, 0x9CC540 reached 0 times, record index -1 (not in the table)".
 * loco_reached -1: the 0x9CC540 probe is not hooked; record_index -2: the records were not read (no dump yet). */
void DsPostureSendLine(uint32_t hash, uint32_t event, uint32_t entity, int loco_reached, int record_index, char* out,
                       size_t size);

#endif
