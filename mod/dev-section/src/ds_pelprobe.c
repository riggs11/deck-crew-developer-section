/* PELPROBE, the pure part (ds_pelprobe.h). */
#include "ds_pelprobe.h"

#include <string.h>

void DsPelReset(DsPel* p)
{
    memset(p, 0, sizeof *p);
}

int DsPelOpen(DsPel* p)
{
    if (p->windows >= PEL_BEACONS_MAX) return 0;
    p->windows++;
    p->left = PEL_WINDOW;
    p->beacon_lines = p->req_lines = p->spawn_lines = p->stage_lines = 0;
    p->mgr_lines = p->nav_lines = p->check_lines = p->pos_lines = 0;
    p->mgr_seen = 0;
    p->pelican = 0;
    p->pos_clock = 0;
    p->landed_clock = 0;
    p->landed_lines = 0;
    memset(p->track_p, 0, sizeof p->track_p);
    memset(p->track_stage, 0, sizeof p->track_stage);
    return 1;
}

void DsPelTick(DsPel* p, float dt)
{
    if (p->left <= 0) return;
    p->left -= dt;
    if (p->left < 0) p->left = 0;
}

int DsPelOpenNow(const DsPel* p)
{
    return p->left > 0;
}

int DsPelTake(int* used, int budget)
{
    if (*used >= budget) return 0;
    (*used)++;
    return 1;
}

static uint32_t U32(const uint8_t* b, size_t at)
{
    uint32_t v;
    memcpy(&v, b + at, 4);
    return v;
}

static uint64_t U64(const uint8_t* b, size_t at)
{
    uint64_t v;
    memcpy(&v, b + at, 8);
    return v;
}

void DsPelRowParse(const uint8_t* row, DsPelRow* out)
{
    out->delivery = U32(row, PEL_ROW_DELIVERY);
    memcpy(&out->callin, row + PEL_ROW_CALLIN, 4);
    out->payloads_at = U64(row, PEL_ROW_PAYLOADS);
    out->payload_n = U32(row, PEL_ROW_PAYLOAD_N);
    out->flags = row[PEL_ROW_FLAGS];
}

int DsPelRegistered(const uint8_t* table, uint64_t resource)
{
    for (uint32_t i = 0, at = (uint32_t)(resource % PEL_REG_SLOTS); i < PEL_REG_SLOTS; i++, at = (at + 1) % PEL_REG_SLOTS)
    {
        uint64_t r = U64(table, (size_t)at * 16);
        if (r == 0) return 0;
        if (r == resource) return 1;
    }
    return 0;
}

int DsPelSlot(const uint8_t* table, uint64_t resource, uint32_t* slot, uint32_t* index)
{
    for (uint32_t i = 0, at = (uint32_t)(resource % PEL_REG_SLOTS); i < PEL_REG_SLOTS; i++, at = (at + 1) % PEL_REG_SLOTS)
    {
        uint64_t r = U64(table, (size_t)at * 16);
        if (r == 0) return 0;
        if (r == resource)
        {
            *slot = at;
            *index = U32(table, (size_t)at * 16 + 8);
            return 1;
        }
    }
    return 0;
}

int DsPelCounts(DsPel* p, uint32_t thrown, uint32_t landed)
{
    if (p->mgr_seen && p->mgr_thrown == thrown && p->mgr_landed == landed) return 0;
    p->mgr_seen = 1;
    p->mgr_thrown = thrown;
    p->mgr_landed = landed;
    return 1;
}

int DsPelStage(DsPel* p, uint64_t record, int32_t stage)
{
    for (int i = 0; i < PEL_TRACK; i++)
        if (p->track_p[i] == record)
        {
            if (p->track_stage[i] == stage) return 0;
            p->track_stage[i] = stage;
            return 1;
        }
    for (int i = 0; i < PEL_TRACK; i++)
        if (!p->track_p[i])
        {
            p->track_p[i] = record;
            p->track_stage[i] = stage;
            return 1;
        }
    return -1;
}

int DsPelZero(const uint8_t* b, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (b[i]) return 0;
    return 1;
}

const char* DsPelName(uint64_t resource)
{
    return resource == PEL_PELICAN ? "pelican" : resource == PEL_BALL ? "ball" : resource == PEL_LOCATOR ? "locator" : NULL;
}
