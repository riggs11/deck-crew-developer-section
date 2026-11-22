/* SHIP check: compare, log text and the weapons verdict. No HellForge calls here (see ds_ship.h). */
#include <stdio.h>
#include <string.h>
#include "ds_ship.h"

static const char* const kMapNames[DS_SC_MAP_COUNT] = {"inventory", "wielder", "avatar", "health", "motion", "faction"};

const char* DsScMapName(DsScMap m) { return (unsigned)m < DS_SC_MAP_COUNT ? kMapNames[m] : "?"; }

int DsScChanged(const DsScSample* a, const DsScSample* b)
{
    return a->state != b->state || a->avatar != b->avatar || a->descriptor != b->descriptor
        || a->resource != b->resource || a->unit != b->unit || memcmp(a->map, b->map, sizeof a->map) != 0
        || a->projectiles != b->projectiles || a->component_world != b->component_world
        || a->entity_manager != b->entity_manager || a->weapon_manager != b->weapon_manager
        || a->combat_queues != b->combat_queues || a->game_mode != b->game_mode || a->presenter != b->presenter
        || a->depth != b->depth || a->status_on != b->status_on || a->flag_538 != b->flag_538;
}

static const char* YesNo(int v) { return v ? "yes" : "no"; }

static size_t Put(char* out, size_t size, size_t at, const char* fmt, const char* a, const char* b)
{
    if (at >= size) return at;
    int n = snprintf(out + at, size - at, fmt, a, b);
    return n > 0 ? at + (size_t)n : at;
}

void DsScLine(const DsScSample* s, char* out, size_t size)
{
    char head[96], num[64];
    if (!s->avatar) snprintf(head, sizeof head, "avatar none seen");
    else if (!s->descriptor) snprintf(head, sizeof head, "avatar %u no descriptor", s->avatar);
    else snprintf(head, sizeof head, "avatar %u resource %016llx unit %u", s->avatar, (unsigned long long)s->resource,
        s->unit);
    size_t at = (size_t)snprintf(out, size, "SHIP check (state %u): %s;", s->state, head);
    for (int m = 0; m < DS_SC_MAP_COUNT; m++)
        at = Put(out, size, at, " %s %s,", kMapNames[m], s->map[m] < 0 ? "no manager" : s->map[m] ? "yes" : "no");
    if (at && at < size && out[at - 1] == ',') out[--at] = ';', at++;
    if (s->projectiles < 0) snprintf(num, sizeof num, "no system");
    else snprintf(num, sizeof num, "%d", s->projectiles);
    at = Put(out, size, at, " projectiles %s%s;", num, "");
    at = Put(out, size, at, " component world %s, entity manager %s,", YesNo(s->component_world), YesNo(s->entity_manager));
    at = Put(out, size, at, " weapon manager %s, combat queues %s;", YesNo(s->weapon_manager), YesNo(s->combat_queues));
    if (s->game_mode < 0) snprintf(num, sizeof num, "?");
    else snprintf(num, sizeof num, "%d", s->game_mode);
    at = Put(out, size, at, " game mode %s%s;", num, "");
    if (s->presenter < 0) snprintf(num, sizeof num, "?");
    else snprintf(num, sizeof num, "%d depth %d", s->presenter, s->depth);
    at = Put(out, size, at, " menu presenter %s%s;", num, "");
    if (s->status_on < 0) snprintf(num, sizeof num, "?");
    else snprintf(num, sizeof num, "%d", s->status_on);
    at = Put(out, size, at, " status %s%s;", num, "");
    if (s->flag_538 < 0) snprintf(num, sizeof num, "?");
    else snprintf(num, sizeof num, "%d", s->flag_538);
    Put(out, size, at, " 538 %s%s", num, "");
}

const char* DsScVerdict(const DsScSample* s)
{
    if (!s->avatar || !s->descriptor) return "no Helldiver body seen";
    if (s->map[DS_SC_INVENTORY] < 0 || s->map[DS_SC_WIELDER] < 0) return "inventory or wielder system missing";
    if (!s->map[DS_SC_INVENTORY] || !s->map[DS_SC_WIELDER]) return "the body has no inventory or wielder record";
    if (s->projectiles < 0) return "projectile system missing";
    if (s->projectiles != 1) return "projectiles not running";
    if (!s->weapon_manager || !s->combat_queues) return "weapon manager or combat queues missing";
    return "weapons possible";
}

const uint32_t kDsScTrOffsets[DS_SC_TR_WORDS] = {0x18, 0x1C, 0x44, 0x7C, 0xB4, 0xEC, 0xD28, 0xD2C};

int DsScTrChanged(const DsScTransition* a, const DsScTransition* b)
{
    if (a->state != b->state || a->peers_read != b->peers_read || a->words_read != b->words_read) return 1;
    if (a->peers_read && (a->peer_b398 != b->peer_b398 || a->peer_b3a8 != b->peer_b3a8)) return 1;
    return a->words_read && memcmp(a->word, b->word, sizeof a->word) != 0;
}

void DsScTrLine(const DsScTransition* t, char* out, size_t size)
{
    char peers[96];
    if (!t->peers_read) snprintf(peers, sizeof peers, "peer ?");
    else snprintf(peers, sizeof peers, "peer b398=0x%llx b3a8=0x%llx (guard %s)", (unsigned long long)t->peer_b398,
        (unsigned long long)t->peer_b3a8, !t->peer_b3a8 || t->peer_b3a8 == t->peer_b398 ? "ok" : "blocked");
    size_t at = (size_t)snprintf(out, size, "SHIP transition (state %u): %s; block", t->state, peers);
    for (int i = 0; i < DS_SC_TR_WORDS && at < size; i++)
    {
        int n = t->words_read ? snprintf(out + at, size - at, " +%x=%u", kDsScTrOffsets[i], t->word[i])
                              : snprintf(out + at, size - at, " +%x=?", kDsScTrOffsets[i]);
        if (n > 0) at += (size_t)n;
    }
}
