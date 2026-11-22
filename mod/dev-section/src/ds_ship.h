/* SHIP check (Backend proposal, read only): does the Super Destroyer's world have what weapons and stratagems need?
 * Sample compare and log text; no HellForge calls here (offline tests link this file). */
#ifndef DS_SC_H
#define DS_SC_H

#include <stddef.h>
#include <stdint.h>

#define DS_SC_HELLDIVER 0x4D1C334D294DFA97ull /* avatar_helldiver: the body on the ship and in the mission (run 3) */

typedef enum DsScMap
{
    DS_SC_INVENTORY,  /* InventoryManager +0x28 */
    DS_SC_WIELDER,    /* WielderManager +0x30 */
    DS_SC_AVATAR,     /* AvatarManager +0xF8 */
    DS_SC_HEALTH,     /* HealthManager +0x1030 */
    DS_SC_MOTION,     /* MotionManager +0x48A0 */
    DS_SC_FACTION,    /* FactionManager +0x12050 */
    DS_SC_MAP_COUNT
} DsScMap;

/* Each map: -1 its manager is missing (global 0), 0 the avatar is not in it, 1 found. */
typedef struct DsScSample
{
    uint32_t state;
    uint32_t avatar;           /* the last Helldiver spawn (0 none seen) */
    int descriptor;            /* EntityDescriptor answered */
    uint64_t resource;         /* descriptor +0 */
    uint32_t unit;             /* descriptor +0xC */
    int8_t map[DS_SC_MAP_COUNT];
    int projectiles;           /* ProjectileSystem +0x28: -1 system missing, else the byte (1 = running) */
    int component_world, entity_manager, weapon_manager, combat_queues; /* 1 non-zero */
    int game_mode;             /* GameMode +8: -1 missing, else the value (1 in a mission) */
    int presenter, depth;      /* MenuStates +0x4294 / +0x42B0; -1 missing */
    int status_on;             /* [game.dll+0x347CE40] +0x40C808 (u8; Mission enter sets 1 at 0xAC6435; the status system
                                  reads it): -1 not readable */
    int flag_538;              /* [game.dll+0x346D510] +0x538 (u8; Mission enter 0xAC644A and Ship enter 0xAD9FF1 set 1):
                                  -1 not readable */
} DsScSample;

/* The launch transition (Code Research, research/code/ship-code-findings.md s.5): StartTransition game.dll+0x1350680
 * (LocalUser, 3 = to mission / 2 = to ship), guarded by LocalUser +0xB3A8 == 0 or == +0xB398, works on the block at
 * LocalUser +0x159B0 (it clears block +0x1C, +0x44, +0x7C, +0xB4, +0xEC first). Words logged as u32; meanings unverified
 * beyond: +0x18 = Khi's host flag (+0x159C8), +0x1C = Khi's "stage" (+0x159CC), +0xD28 / +0xD2C = the synced Load's
 * +0x166D8 / destination +0x166DC. */
#define DS_SC_TR_WORDS 8
extern const uint32_t kDsScTrOffsets[DS_SC_TR_WORDS]; /* block offsets 0x18, 0x1C, 0x44, 0x7C, 0xB4, 0xEC, 0xD28, 0xD2C */
typedef struct DsScTransition
{
    uint32_t state;
    int peers_read, words_read;
    uint64_t peer_b398, peer_b3a8; /* LocalUser +0xB398 (this machine's peer), +0xB3A8 (StartTransition's guard) */
    uint32_t word[DS_SC_TR_WORDS];
} DsScTransition;
int DsScTrChanged(const DsScTransition* a, const DsScTransition* b);
/* "SHIP transition (state 3): peer b398=0x.. b3a8=0x.. (guard ok|blocked); block +18=1 +1c=0 ... +d2c=2" ("?" when not
 * read). guard ok = b3a8 is 0 or equals b398 (StartTransition goes on). */
void DsScTrLine(const DsScTransition* t, char* out, size_t size);

const char* DsScMapName(DsScMap m);
int DsScChanged(const DsScSample* a, const DsScSample* b);
/* "SHIP check (state 3): avatar 481 resource 4d1c334d294dfa97 unit 10399; inventory yes, wielder yes, avatar yes,
 * health yes, motion yes, faction yes; projectiles 1; component world yes, entity manager yes, weapon manager yes,
 * combat queues yes; game mode 0; menu presenter 0 depth 1; status 0; 538 1" ("no", "no manager", "?" where they
 * apply). */
void DsScLine(const DsScSample* s, char* out, size_t size);
/* What the sample says about weapons on the ship: "weapons possible" when the avatar is in the inventory and wielder
 * maps and projectiles run; else the first missing piece. */
const char* DsScVerdict(const DsScSample* s);

#endif
