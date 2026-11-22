/* PELPROBE (Backend, mod/proposals/backend/pelican-probe): log-only view of a delivery-3 (Pelican) call-in on the
 * ship, gate by gate. The pure part: the row's fields, the registration table scan, the window and line budgets, the
 * line texts. No HellForge calls here (offline tests link this file). */
#ifndef DS_PELPROBE_H
#define DS_PELPROBE_H

#include <stddef.h>
#include <stdint.h>

/* game.dll rvas and offsets (build 25480438; CODE unless marked) */
#define PEL_ROWS 0x37CB600u          /* u64[type]: the stratagem settings rows (0x6ABE62) */
#define PEL_ROW_BYTES 0x180u         /* the part of a row read */
#define PEL_ROW_BEACON_FLAGS 0x170u  /* u8: beacon_flags, bit 1 = stick only within 0.1 m of navmesh (SDK) */
#define PEL_ROW_DELIVERY 0x3Cu       /* u32: 0 Eagle, 1 orbital, 2 hellpod, 3 Pelican, ... (hellforge_components.h) */
#define PEL_ROW_CALLIN 0x54u         /* float: the call-in time, s */
#define PEL_ROW_PAYLOADS 0x98u       /* u64*: payload resources, in pairs {carrier, cargo} (0x6AD15E..0x6AD1D4) */
#define PEL_ROW_PAYLOAD_N 0xA0u      /* u32: their count */
#define PEL_ROW_FLAGS 0x128u         /* u8: bit 1 -> record +0x7B8 */
#define PEL_WORLD 0x346BF98u         /* the entity world (0x5EBF77) */
#define PEL_WORLD_REGISTERED 0xF12898u /* pointer: 28 slots {u64 resource, u32 index} from resource % 28 (HellForge's spawn_pelican) */
#define PEL_WORLD_CONTEXT 0xF3EF28u  /* 0x8A0 bytes: the world's default spawn context, all zero as reviewed (HellForge) */
#define PEL_REG_SLOTS 28u
#define PEL_RECORD_BYTES 0x8A0u      /* the beacon record = the spawn context (RequestEntitySpawn +0x48) */
#define PEL_RECORD_STEP 0x898u       /* u32: 0xA set before the payload spawn (0x6AD90F) */
#define PEL_RECORD_CARRIER 0x3D8u    /* u64: payload[2i] (0x6AD1D4) */
#define PEL_RECORD_HOVER 0x610u      /* 3 floats: a transport Pelican's hover point */
#define PEL_REQ_SPAWN 0xFD9710u      /* RequestEntitySpawn(out, resource, spawn 0x58) */
#define PEL_REQ_HEAD "4C 8B DC 49 89 5B 10 49 89 73 20 57 48 81 EC A0"
#define PEL_TRANSPORT_UPDATE 0x45C760u /* PelicanTransportUpdate(ctx {EntityInfo*, P*}), P+0 the stage */
#define PEL_TRANSPORT_HEAD "48 89 5C 24 18 55 48 8B EC 48 83 EC 60 48 8B 05"

/* v2: the landing path and the payload loop (Code Research's pelican-gates.md rounds 2-3, CODE) */
#define PEL_BEACON_UPDATE 0x6AB3E0u  /* the beacon manager's update(mgr, dt): +0x34 thrown, +0x38 landed (counts) */
#define PEL_BEACON_UPDATE_HEAD "4C 8B DC 55 53 56 48 8D 6C 24 80 48 81 EC 80 01"
#define PEL_MGR_THROWN 0x34u
#define PEL_MGR_LANDED 0x38u
#define PEL_NAV_SNAP 0x9305C0u       /* (nav, const float* in, float* out) -> 2 = none: bit-1 site 0x6A4068 */
#define PEL_NAV_SNAP_HEAD "48 89 5C 24 20 57 48 83 EC 40 F2 0F 10 02 49 8B"
#define PEL_PAYLOAD_CHECK 0x878410u  /* 0 ends 0x6ABDB0's payload loop (0x6AD1BB -> 0x6AD9D8) */
#define PEL_PAYLOAD_CHECK_HEAD "40 55 53 56 57 41 55 41 57 48 8D AC 24 58 F6 FF"
#define PEL_BEACON_CODE_LO 0x69F000u /* return addresses in the beacon code (0x69FCB0 .. 0x6ADB32) */
#define PEL_BEACON_CODE_HI 0x6AE200u

/* v3: the ball's own manager B (Code Research round 4, CODE: the ball update 0x6A05D0) */
#define PEL_BALLS 0x3326D98u         /* B: +0x20 count, +0x48 u64[i] -> {+8 entity, +0xC unit}, +0x50 A[i] 0x4C, +0x60 C[i] 0x28 */
#define PEL_BALLS_COUNT 0x20u
#define PEL_BALLS_LIST 0x48u
#define PEL_BALLS_A 0x50u            /* A: +0x10 spawn position, +0x40 the landed timer, +0x44 (7.5 at add) */
#define PEL_BALLS_C 0x60u            /* C: +0 landed / stuck, +1 done, +8 the stratagem type */
#define PEL_ENGINE_API 0x3326308u    /* [*this]+0x18 -> the unit API; +0x88 (unit) -> its position (0x6A0846..0x6A0855) */
#define PEL_GAME 0x3326340u
#define PEL_GAME_LEVEL 0xAE288u
#define PEL_LEVEL_BOUND 0xF74750u    /* (level, pos) -> cell or 0; ball removed when cell +0x12C > pos.z (0x6A087B..0x6A08A1) */
#define PEL_LEVEL_BOUND_HEAD "48 89 5C 24 10 57 48 83 EC 20 48 83 39 00 48 8B"
#define PEL_BUDGET_TRACK 40  /* the ball's track, every 0.25 s for 10 s */
/* v3.1: the landed list's activation test in 0x6AB3E0 (0x6AB812..0x6ABC72, CODE): per landed beacon i,
 * E = *(mgr+0x78) + i*0x40 (+0 countdown, +4 threshold, +0xC type, +0x3C started) and R = *(mgr+0x68) + i*0x8E8
 * (+0x8E0 state, 2 = done: skipped; +0x8E4 must be 0). The countdown falls by dt (0x6ABB32); 0x6ABDB0 runs when it
 * crosses the threshold (0x6ABB58..0x6ABB7F) with +0x8E4 == 0. */
#define PEL_MGR_E 0x78u
#define PEL_MGR_R 0x68u
#define PEL_E_STRIDE 0x40u
#define PEL_R_STRIDE 0x8E8u
#define PEL_BUDGET_LANDED 40 /* landed-list samples, every 0.5 s */
/* v3.2: the HUD's availability test (Code Research, CODE) */
#define PEL_AVAIL_TEST 0x66CDB0u      /* (rcx, player record, slot, u8* out) -> al can call; fails to 0x66D1BA */
#define PEL_AVAIL_TEST_END 0x66D200u
#define PEL_AVAIL_TEST_HEAD "48 89 5C 24 10 48 89 6C 24 18 56 41 54 41 55 41"
#define PEL_ZONE1 0x5D9A40u           /* objective zone of the position: *ret == -1 none (call 0x66D02C) */
#define PEL_ZONE1_HEAD "40 55 53 48 8D 6C 24 D8 48 81 EC 28 01 00 00 44"
#define PEL_ZONE2 0x5DEB60u           /* the zone's entry for the stratagem: NULL none (call 0x66D050) */
#define PEL_ZONE2_HEAD "40 53 48 83 EC 20 48 8B CA 41 8B D8 E8 0F BD F1"
#define PEL_ZONE3 0x5D1900u           /* != 0 refuses (call 0x66D069) */
#define PEL_ZONE3_HEAD "48 89 5C 24 08 57 48 83 EC 20 41 8B D8 83 FA FF"
#define PEL_AVAIL_SLOTS 16
/* v3.5: the beacon manager's add (CODE) */
#define PEL_STRAT_MGR 0x33266B0u      /* M (0x6AF71F; also ActivateStratagemBeacon's manager): +0x30 all, +0x34, +0x38 landed */
#define PEL_ADD 0x6AF710u             /* (_, entity record, component data): data[0] != 0 -> landed */
#define PEL_ADD_HEAD "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48"
#define PEL_ADD2 0x6AF7F0u            /* the sibling add */
#define PEL_ADD2_HEAD "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57"
#define PEL_ENABLE 0x6AFA20u          /* M's enable callback (jmp at 0x518A03): +0x38 += 1 (Code Research round 7) */
#define PEL_ENABLE_HEAD "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57"
#define PEL_REMOVE_CB 0x6AFD30u       /* M's remove callback (jmp at 0x518A13): +0x38 -= 1 */
#define PEL_REMOVE_CB_HEAD "4C 89 44 24 18 48 89 4C 24 08 53 55 56 57 48 81"
#define PEL_BUDGET_ADD 40
#define PEL_BUDGET_DROP 30             /* v3.10: drop-point solver / 0x6AA1C0 / free-spot lines, per session */
/* v3.6: the flag 0x6A2A30 tests after the logical entity's spawn (0x6A2E6E..0x6A2E94, CODE): row2 = type ? *(game.dll+
 * 0x4783000)[type] : game.dll+0x37CB470; byte +0x78 bit 2 set -> 0x6A345F (the chunk ending in RemoveEntity at
 * 0x6A34E1), clear -> on. */
#define PEL_ROWS2 0x4783000u
#define PEL_ROW0 0x37CB470u
#define PEL_ROW2_FLAG 0x78u
#define PEL_BUDGET_REMOVE 16          /* v3.3: RemoveEntity calls for the ball or from the beacon code, per session */
#define PEL_BUDGET_AVAIL 160          /* per session (ship and missions): a slot's line on a change, at most once a second */

#define PEL_PELICAN 0x75BE82ED8592A6B3ull  /* Pelican Transport (shuttle_transport, behaviour 667) */
#define PEL_BALL 0x10631A43E2E7F735ull     /* the thrown beacon */
#define PEL_LOCATOR 0x16F397CA5F51F271ull  /* r_beacon/locator_beacon */

#define PEL_WINDOW 40.0f   /* seconds after a beacon on the ship */
#define PEL_PAYLOADS_MAX 8
#define PEL_BUDGET_BEACON 12 /* lines per beacon: the beacon, payloads, after */
#define PEL_BUDGET_REQ 24    /* RequestEntitySpawn lines per window */
#define PEL_BUDGET_SPAWN 24  /* spawn lines per window */
#define PEL_BUDGET_STAGE 24  /* Pelican stage lines per window */
#define PEL_BEACONS_MAX 4    /* windows per session */
#define PEL_TRACK 4          /* Pelican behaviour records followed */
#define PEL_BUDGET_MGR 16    /* beacon manager count changes */
#define PEL_BUDGET_NAV 16    /* navmesh snap calls from the beacon code */
#define PEL_BUDGET_CHECK 12  /* 0x878410 calls from 0x6ABDB0 */
#define PEL_BUDGET_POS 30    /* the Pelican's position, every 0.5 s */
#define PEL_BUDGET_REG 8     /* registry / can_get lines */

typedef struct DsPelRow
{
    uint32_t delivery, payload_n;
    float callin;
    uint64_t payloads_at;     /* the pointer at +0x98 */
    uint8_t flags;
} DsPelRow;

typedef struct DsPel
{
    float left;               /* seconds left in the window; 0 closed */
    int windows;
    int beacon_lines, req_lines, spawn_lines, stage_lines;
    int mgr_lines, nav_lines, check_lines, pos_lines;
    uint32_t mgr_thrown, mgr_landed;  /* last counts logged */
    int mgr_seen;
    uint32_t pelican;                 /* the Pelican entity seen in this window, 0 none */
    float pos_clock;
    void* mgr;                        /* v3.1: the beacon manager seen by the 0x6AB3E0 hook */
    float landed_clock;
    int landed_lines;
    uint64_t track_p[PEL_TRACK];
    int32_t track_stage[PEL_TRACK];
} DsPel;

void DsPelReset(DsPel* p);
/* A beacon on the ship: opens a window (1), or 0 when the session's windows are used. */
int DsPelOpen(DsPel* p);
void DsPelTick(DsPel* p, float dt);
int DsPelOpenNow(const DsPel* p);
/* Takes one line of a budget: 1 log it, 0 over budget. */
int DsPelTake(int* used, int budget);
/* The row's fields from PEL_ROW_BYTES bytes. */
void DsPelRowParse(const uint8_t* row, DsPelRow* out);
/* HellForge's scan of the registration table (PEL_REG_SLOTS x 16 bytes): 1 found, 0 not (empty slot or all seen). */
int DsPelRegistered(const uint8_t* table, uint64_t resource);
/* The resource's slot in the registry (PEL_REG_SLOTS x 16 bytes): 1 found (*slot, *index), 0 not. */
int DsPelSlot(const uint8_t* table, uint64_t resource, uint32_t* slot, uint32_t* index);
/* The beacon manager's counts: 1 when changed since the last call (log it). */
int DsPelCounts(DsPel* p, uint32_t thrown, uint32_t landed);
/* A Pelican behaviour record's stage seen: 1 when it is new or changed (log it), 0 the same; -1 no slot left. */
int DsPelStage(DsPel* p, uint64_t record, int32_t stage);
/* 1 when every byte is zero. */
int DsPelZero(const uint8_t* b, size_t n);
/* A resource's short name for the lines ("pelican", "ball", "locator"; NULL other). */
const char* DsPelName(uint64_t resource);

#endif
