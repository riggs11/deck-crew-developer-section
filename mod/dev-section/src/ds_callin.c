/* ship_callin: decision, record and log text. No HellForge calls here (see ds_callin.h). */
#include <stdio.h>
#include <string.h>
#include "ds_callin.h"

DsCiAction DsCiDecide(const DsCiInputs* in, const char** why)
{
    *why = NULL;
    if (!in->enabled || in->state != 3 || !in->chosen || in->fired) return DS_CI_IDLE;
    if (!in->code_ok) { *why = "game code differs from the reviewed bytes"; return DS_CI_REFUSE; }
    if (in->solo_host != 1) { *why = in->solo_host < 0 ? "players / host not readable" : "not the solo host"; return DS_CI_REFUSE; }
    if (in->chosen != DS_CI_MORTAR) { *why = "only the Mortar Sentry (117) is called in this test"; return DS_CI_REFUSE; }
    if (in->package == 0) { *why = "the Mortar Sentry package was refused"; return DS_CI_REFUSE; }
    if (in->package == 1) { *why = "the Mortar Sentry package is loading"; return DS_CI_WAIT; }
    if (!in->have_pos) { *why = "no Helldiver position"; return DS_CI_WAIT; }
    return DS_CI_GO;
}

void DsCiRecord(uint8_t rec[DS_CI_RECORD], const float pos[3])
{
    memset(rec, 0, DS_CI_RECORD);
    memcpy(rec + DS_CI_POS_AT, pos, 12);
}

void DsCiHexLine(const char* tag, const uint8_t* p, size_t n, size_t at, char* out, size_t size)
{
    int w = snprintf(out, size, "SBALL capture %s +0x%03zx:", tag, at);
    size_t used = w > 0 ? (size_t)w : 0;
    for (size_t i = 0; i < n && used + 4 < size; i++)
    {
        int k = snprintf(out + used, size - used, " %02x", p[i]);
        if (k > 0) used += (size_t)k;
    }
}

size_t DsCiNonZero(const uint8_t* p, size_t n)
{
    size_t c = 0;
    for (size_t i = 0; i < n; i++) c += p[i] != 0;
    return c;
}

int DsCiHandChanged(const DsCiHand* a, const DsCiHand* b)
{
    return a->state != b->state || a->read != b->read || a->sel != b->sel || a->hand != b->hand
        || a->hand_res != b->hand_res || a->in_map != b->in_map || a->map_index != b->map_index || a->rec8 != b->rec8
        || a->extra != b->extra || a->extra_res != b->extra_res || a->mode != b->mode || a->chosen != b->chosen;
}

void DsCiHandLine(const DsCiHand* h, char* out, size_t size)
{
    if (!h->read)
    {
        snprintf(out, size, "SBALL hand (state %u): no inventory record; mode %d, chosen 0x%x", h->state, h->mode, h->chosen);
        return;
    }
    char map[48];
    if (h->in_map < 0) snprintf(map, sizeof map, "no ball map");
    else if (!h->in_map) snprintf(map, sizeof map, "no");
    else snprintf(map, sizeof map, "yes (index %u, +8 %u)", h->map_index, h->rec8);
    snprintf(out, size, "SBALL hand (state %u): sel %u, hand %u (resource %llx), in ball map %s, +0x18 %u (resource %llx), "
        "mode %d, chosen 0x%x", h->state, h->sel, h->hand, (unsigned long long)h->hand_res, map, h->extra,
        (unsigned long long)h->extra_res, h->mode, h->chosen);
}

const char* DsCiFollowVerdict(const DsCiFollow* f)
{
    if (f->activated && f->beacon && f->spawns) return "delivery started: the beacon activated and entities spawned";
    if (f->since < DS_CI_FOLLOW) return NULL;
    if (!f->activated) return "FAIL: the call never reached ActivateStratagemBeacon";
    if (!f->beacon) return "FAIL: no stratagem event (HF_ON_STRATAGEM) for the call";
    return "FAIL: the beacon activated but nothing spawned (entity registration on the ship?)";
}
