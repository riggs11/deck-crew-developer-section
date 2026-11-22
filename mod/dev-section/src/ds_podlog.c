/* PODLOG: window, tracking and log text. No HellForge calls here (see ds_podlog.h). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ds_podlog.h"

void DsPodReset(DsPodLog* p)
{
    memset(p, 0, sizeof *p);
    p->beacon_at = -1;
}

int DsPodArm(DsPodLog* p, uint32_t chosen)
{
    if (!chosen || (p->phase != DS_POD_IDLE && p->phase != DS_POD_DONE)) return 0;
    DsPodReset(p);
    p->phase = DS_POD_ARMED;
    p->chosen = chosen;
    return 1;
}

void DsPodBeacon(DsPodLog* p, uint32_t type, const float pos[3])
{
    if (p->phase != DS_POD_ARMED) return;
    (void)type;
    p->phase = DS_POD_ACTIVE;
    p->beacon_at = p->clock;
    memcpy(p->beacon, pos, sizeof p->beacon);
}

int DsPodSpawn(DsPodLog* p, uint32_t entity, uint64_t resource)
{
    if (p->phase != DS_POD_ARMED && p->phase != DS_POD_ACTIVE) return -1;
    for (int i = 0; i < p->count; i++)
        if (p->e[i].entity == entity) return 1;
    if (p->count >= DS_POD_TRACK) { p->dropped++; return 0; }
    DsPodEntity* e = &p->e[p->count++];
    memset(e, 0, sizeof *e);
    e->entity = entity;
    e->resource = resource;
    e->spawned_at = p->clock;
    return 1;
}

int DsPodTick(DsPodLog* p, float dt)
{
    if (p->phase != DS_POD_ARMED && p->phase != DS_POD_ACTIVE) return 0;
    p->clock += dt;
    if ((p->phase == DS_POD_ACTIVE && p->clock - p->beacon_at >= DS_POD_AFTER)
        || (p->phase == DS_POD_ARMED && p->clock >= DS_POD_NO_BEACON))
    {
        p->phase = DS_POD_DONE;
        return 1;
    }
    return 0;
}

int DsPodPosition(DsPodLog* p, int i, const float pos[3], int* bad)
{
    *bad = 0;
    if (i < 0 || i >= p->count) return 0;
    DsPodEntity* e = &p->e[i];
    for (int k = 0; k < 3; k++)
    {
        if (!isfinite(pos[k])) *bad = 1;
        else if (fabsf(pos[k]) > DS_POD_FAR && !*bad) *bad = 2;
    }
    if (p->lines >= DS_POD_LINES || (e->lines >= DS_POD_ENTITY_LINES && !*bad)) return 0;
    if (e->have_pos && !*bad)
    {
        float d2 = 0;
        for (int k = 0; k < 3; k++) d2 += (pos[k] - e->pos[k]) * (pos[k] - e->pos[k]);
        if (d2 < DS_POD_MOVED * DS_POD_MOVED) return 0;
    }
    memcpy(e->pos, pos, sizeof e->pos);
    e->have_pos = 1;
    e->lines++;
    p->lines++;
    return 1;
}

void DsPodLine(const DsPodLog* p, int i, int bad, char* out, size_t size)
{
    const DsPodEntity* e = &p->e[i];
    char above[48] = "";
    if (p->beacon_at >= 0 && !bad) snprintf(above, sizeof above, ", %.1f m above the beacon", (double)(e->pos[2] - p->beacon[2]));
    snprintf(out, size, "PODLOG +%.3f s entity %u (%016llx) at %.1f %.1f %.1f%s%s", (double)p->clock, e->entity,
        (unsigned long long)e->resource, (double)e->pos[0], (double)e->pos[1], (double)e->pos[2], above,
        bad == 1 ? " NaN" : bad == 2 ? " FAR" : "");
}
