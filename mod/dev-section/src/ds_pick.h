/* Pick probe (auto_route addition, read only): the war-table pick the ship's hellpod launch (game.dll 0xAD91C0) reads,
 * the ClientSynchronizer's destination and the cutscene queue. Sample compare, the mission lookup over a copy of the
 * galaxy's list, and log text; no HellForge calls here (offline tests link this file). */
#ifndef DS_PICK_H
#define DS_PICK_H

#include <stddef.h>
#include <stdint.h>

#define DS_PICK_STRIDE 0x4Cu      /* galaxy mission record (0x12D1F90: add rax, 0x4c) */
#define DS_PICK_KEY_A 0x2Cu       /* record +0x2C == the pick's +0x17A2A4 ([rax-0x10] with rax = record +0x3C) */
#define DS_PICK_KEY_B 0x3Cu       /* record +0x3C == the pick's +0x17A2A8 */
#define DS_PICK_ROW 0x30u         /* record +0x30: the mission row (0xAD92DB; valid < 162) */
#define DS_PICK_ROWS 162u
#define DS_PICK_MAX_RECORDS 2048u /* a count above this is logged and not searched */

/* Each *_read is 1 when the read worked; a value not read prints as "?". */
typedef struct DsPickSample
{
    int pick_read, count_read, record_read, dest_read, cut_read;
    int32_t pick;        /* galaxy +0x17A298 (< 0: no pick; 0xAD92B7) */
    uint32_t key_a;      /* galaxy +0x17A2A4 */
    uint32_t key_b;      /* galaxy +0x17A2A8 */
    uint32_t count;      /* galaxy +0xFFC08: records in the mission list */
    int32_t index;       /* the record found for (key_a, key_b), -1 none */
    uint32_t row;        /* that record's +0x30 */
    uint32_t dest;       /* LocalUser +0x166DC: synced Load's destination (2 PrepareShip, 3 PrepareMission) */
    uint32_t dest2;      /* LocalUser +0x166D8 (tested == 3 beside it at 0xB917AA) */
    uint32_t cutscene;   /* [game.dll+0x346D530] +0x1910 (6 after "ship_hellpod_launch" is queued: 0xAD9506) */
} DsPickSample;

/* The first record of list[count] (a copy of galaxy +0xF9A10, DS_PICK_STRIDE bytes each, bytes = its size) whose
 * +0x2C == key_a and +0x3C == key_b, as 0x12D1F90 finds it: its index, or -1 (also when bytes is too short). */
int32_t DsPickFind(const uint8_t* list, size_t bytes, uint32_t count, uint32_t key_a, uint32_t key_b);
/* The record's +0x30 (its mission row), or 0xFFFFFFFF when index is outside list. */
uint32_t DsPickRow(const uint8_t* list, size_t bytes, int32_t index);

int DsPickChanged(const DsPickSample* a, const DsPickSample* b);
/* "pick sel=0 keys=0x1/0x2 count=12 record=3 row=57 dest=3/0 cut=6" ("?" for a value not read; record=- none). */
void DsPickLine(const DsPickSample* s, char* out, size_t size);

#endif
