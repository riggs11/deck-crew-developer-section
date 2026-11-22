/* ship_callin (Backend proposal): a stratagem called in on the ship from code, the way the game's own mission director
 * calls the Emergency Extraction Beacon at game.dll+0x94FD7F (no ball, no throw): ActivateStratagemBeacon 0x6ABDB0
 * (manager *(0x33266B0), element -1, thrower *(0x3483C4C), &pos, a 0x8A0-byte record with pos at +0x610, type, -1).
 * Plus the read-backs R1-R4 (mod/proposals/backend/ship-stratagems/README.md). Decision, record and log text; no
 * HellForge calls here (offline tests link this file). */
#ifndef DS_CALLIN_H
#define DS_CALLIN_H

#include <stddef.h>
#include <stdint.h>

#define DS_CI_RECORD 0x8A0u          /* the record the game builds at 0x94F9FD..0x94FD3B (rbp+0x5F0 .. +0xE90) */
#define DS_CI_POS_AT 0x610u          /* x, y, z (0x94FC13 / 0x94FCE2 / 0x94FCEB) */
#define DS_CI_MORTAR 117u            /* HF_STRATAGEM_AM12_MORTAR_SENTRY: the only type this test calls */
#define DS_CI_BEACON_UNIT 0x10631A43E2E7F735ull /* content/fac_helldivers/stratagem: the thrown beacon (0x6A33A2) */
#define DS_CI_AHEAD 12.0f            /* m from the Helldiver along +y, on the platform (0.2.23: Main's 12 m) */
#define DS_CI_FOLLOW 20.0f           /* s of spawn / beacon lines after the call */

typedef struct DsCiInputs
{
    int enabled;          /* cfg ship_callin */
    uint32_t state;
    uint32_t chosen;      /* stratagem ctx S +0x14 (0 none) */
    int fired;            /* this chosen was already acted on (called or refused) */
    int code_ok;          /* every code_matches site */
    int solo_host;        /* 1 players 1 and LocalUser +0x159C8 == 1; 0 no; -1 not read */
    int package;          /* the payload package: 2 resident, 1 loading, 0 refused */
    int have_pos;         /* the Helldiver's position read */
} DsCiInputs;

typedef enum DsCiAction { DS_CI_IDLE, DS_CI_WAIT, DS_CI_GO, DS_CI_REFUSE } DsCiAction;
/* IDLE (nothing to do), WAIT (not yet: package loading, no position), GO, REFUSE (log once, mark fired). why: static. */
DsCiAction DsCiDecide(const DsCiInputs* in, const char** why);

/* The game's record: zero, x/y/z at +0x610. */
void DsCiRecord(uint8_t rec[DS_CI_RECORD], const float pos[3]);
/* "SBALL capture <tag> +0x040: 00 01 ..." (n bytes from p, offset at). */
void DsCiHexLine(const char* tag, const uint8_t* p, size_t n, size_t at, char* out, size_t size);
/* Number of non-zero bytes (a captured record's summary). */
size_t DsCiNonZero(const uint8_t* p, size_t n);

/* R1: the hand (inventory record) and the ball map. */
typedef struct DsCiHand
{
    uint32_t state;
    int read;             /* the inventory record was found */
    uint32_t sel;         /* record +0x1C */
    uint32_t hand;        /* record +0x10 (selections 4 and 5) */
    uint64_t hand_res;    /* its resource (0 unknown) */
    int in_map;           /* -1 no ball map, 0 not a key, 1 key */
    uint32_t map_index;
    uint32_t rec8;        /* ball record +8 (must be non-zero, 0xA8F9D6) */
    uint32_t extra;       /* record +0x18 */
    uint64_t extra_res;
    int mode;             /* stratagem mode (flag 73) */
    uint32_t chosen;
} DsCiHand;
int DsCiHandChanged(const DsCiHand* a, const DsCiHand* b);
/* "SBALL hand (state 3): sel 1, hand 0 (resource 0), in ball map no, +0x18 0 (resource 0), mode 1, chosen 0x75" */
void DsCiHandLine(const DsCiHand* h, char* out, size_t size);

/* After the call: what came of it. */
typedef struct DsCiFollow
{
    float since;
    int activated;        /* our call reached ActivateStratagemBeacon's hook */
    int beacon;           /* HF_ON_STRATAGEM fired for it */
    unsigned spawns;      /* entities spawned since the call */
} DsCiFollow;
/* NULL while it runs; else the final line's text ("delivery started: ..." / "FAIL: ..."). */
const char* DsCiFollowVerdict(const DsCiFollow* f);

#endif
