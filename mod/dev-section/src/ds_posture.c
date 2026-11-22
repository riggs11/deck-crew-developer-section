#include <stdio.h>
#include <string.h>
#include "ds_posture.h"

const char* DsPostureName(uint32_t hash)
{
    switch (hash)
    {
    case DS_POSTURE_BRIDGE: return "bridge";
    case DS_POSTURE_STAND: return "stand";
    case DS_POSTURE_STAND_B: return "stand (b)";
    case DS_POSTURE_CROUCH: return "crouch";
    case DS_POSTURE_CROUCH_B: return "crouch (b)";
    case DS_POSTURE_PRONE: return "prone";
    case DS_POSTURE_FLYING: return "flying";
    case DS_POSTURE_WORD1: return "word1";
    default: return NULL;
    }
}

uint32_t DsPostureEvent(uint32_t hash)
{
    switch (hash)
    {
    case DS_POSTURE_STAND: case DS_POSTURE_STAND_B: return DS_POSTURE_STAND;
    case DS_POSTURE_CROUCH: case DS_POSTURE_CROUCH_B: return DS_POSTURE_CROUCH;
    case DS_POSTURE_PRONE: return DS_POSTURE_PRONE;
    default: return 0;
    }
}

int DsPostureMapFind(DsPostureRead read, uintptr_t pairs, uint32_t cap, uint32_t empty, uint32_t mult, uint32_t key,
                     uint32_t* value)
{
    if (!read || !pairs || !cap) return 0;
    uint32_t mask = cap - 1, start = key * mult;
    for (uint32_t i = 0; i < cap; i++)
    {
        uint32_t pair[2];
        if (read(pairs + (uintptr_t)((i + start) & mask) * 8, pair, sizeof pair)) return 0;
        if (pair[0] == key) { *value = pair[1]; return 1; }
        if (pair[0] == empty) return 0;
    }
    return 0;
}

int DsPostureReadTable(DsPostureRead read, uintptr_t table, DsPostureRecord out[DS_POSTURE_RECORDS])
{
    if (!read || !table) return 0;
    for (int k = 0; k < DS_POSTURE_RECORDS; k++)
    {
        uintptr_t at = table + (uintptr_t)k * DS_POSTURE_RECORD_SIZE;
        uint32_t head[2];
        float value;
        if (read(at, head, sizeof head) || read(at + 0x1D0, &value, sizeof value)) return k;
        out[k].hash = head[0];
        out[k].event = head[1];
        out[k].value = value;
    }
    return DS_POSTURE_RECORDS;
}

int DsPostureIndexOf(const DsPostureRecord* records, int n, uint32_t hash)
{
    for (int k = 0; k < n && k < DS_POSTURE_RECORDS; k++)
        if (records[k].hash == hash) return k;
    return -1;
}

DsPostureAct DsPostureDecide(int enabled, int on_ship, int is_avatar, uint32_t hash, int loco_reached, uint32_t last_sent)
{
    if (!enabled) return DS_POSTURE_SKIP_OFF;
    if (!on_ship) return DS_POSTURE_SKIP_STATE;
    if (!is_avatar) return DS_POSTURE_SKIP_ENTITY;
    uint32_t event = DsPostureEvent(hash);
    if (!event) return DS_POSTURE_SKIP_HASH;
    if (loco_reached > 0) return DS_POSTURE_SKIP_GAME;
    if (event == last_sent) return DS_POSTURE_SKIP_SAME;
    return DS_POSTURE_SEND;
}

const char* DsPostureActText(DsPostureAct act)
{
    switch (act)
    {
    case DS_POSTURE_SEND: return "send";
    case DS_POSTURE_SKIP_OFF: return "off (cfg)";
    case DS_POSTURE_SKIP_STATE: return "not on the ship";
    case DS_POSTURE_SKIP_ENTITY: return "not the local avatar";
    case DS_POSTURE_SKIP_HASH: return "no event for this posture";
    case DS_POSTURE_SKIP_GAME: return "the game sent the record's event";
    case DS_POSTURE_SKIP_SAME: return "already sent";
    default: return "?";
    }
}

void DsPostureCallLine(int n, uint32_t entity, uint32_t index, uint64_t ret_rva, char* out, size_t size)
{
    snprintf(out, size, "POSTURE loco #%d: entity %u index %d from game.dll+0x%llX", n, entity, (int)index,
             (unsigned long long)ret_rva);
}

void DsPostureRecordLine(int k, const DsPostureRecord* r, char* out, size_t size)
{
    const char* name = DsPostureName(r->hash);
    snprintf(out, size, "POSTURE rec %d: hash 0x%08X (%s) event 0x%08X value %.3f", k, r->hash, name ? name : "?",
             r->event, (double)r->value);
}

void DsPostureE4Line(const DsPostureRecord* records, int n, char* out, size_t size)
{
    int c = DsPostureIndexOf(records, n, DS_POSTURE_CROUCH), p = DsPostureIndexOf(records, n, DS_POSTURE_PRONE);
    int b = DsPostureIndexOf(records, n, DS_POSTURE_BRIDGE);
    snprintf(out, size, "POSTURE dump: crouch at record %d, prone at record %d, bridge at record %d -> %s", c, p, b,
             n < DS_POSTURE_RECORDS ? "table incomplete" : c < 0 && p < 0 ? "exit E4 (crouch / prone not in the table)"
             : c >= 0 && p >= 0 ? "crouch and prone are in the table (not E4)" : "only one of crouch / prone is in the table");
}

void DsPostureSendLine(uint32_t hash, uint32_t event, uint32_t entity, int loco_reached, int record_index, char* out,
                       size_t size)
{
    const char* name = DsPostureName(hash);
    char loco[24];
    if (loco_reached < 0) snprintf(loco, sizeof loco, "not probed");
    else snprintf(loco, sizeof loco, "reached %d times", loco_reached);
    if (record_index == -2)
        snprintf(out, size, "POSTURE %s: event 0x%08X sent -> entity %u, 0x9CC540 %s, records not read", name ? name : "?",
                 event, entity, loco);
    else if (record_index < 0)
        snprintf(out, size, "POSTURE %s: event 0x%08X sent -> entity %u, 0x9CC540 %s, record index -1 (not in the table)",
                 name ? name : "?", event, entity, loco);
    else
        snprintf(out, size, "POSTURE %s: event 0x%08X sent -> entity %u, 0x9CC540 %s, record index %d", name ? name : "?",
                 event, entity, loco, record_index);
}
