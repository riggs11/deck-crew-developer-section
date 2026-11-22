#include <stdio.h>
#include <string.h>
#include "ds_rack2.h"

const char* const kDsRack2First[DS_RACK2_FIRST] = {
    "AR-23 Liberator", "P-2 Peacemaker", "G-12 High Explosive",
    "SG-225 Breaker", "P-19 Redeemer", "G-16 Impact",
    "JAR-5 Dominator", "GP-31 Grenade Pistol", "G-6 Frag",
    "PLAS-1 Scorcher", "LAS-7 Dagger", "G-23 Stun",
};

static int Usable(const DsRack2PkgRow* r) { return r->entity && r->package; }

static int Taken(const DsFloorItem* out, int k, uint64_t entity)
{
    for (int i = 0; i < k; i++)
        if (out[i].entity == entity) return 1;
    return 0;
}

static void Put(const DsRack2PkgRow* r, DsFloorItem* out, uint8_t* group, int k)
{
    out[k].entity = r->entity;
    out[k].id = r->id;
    out[k].kind = DS_FLOOR_SUPPORT;
    out[k].name = r->name;
    out[k].wanted = NULL;
    group[k] = r->group;
}

int DsRack2PickFrom(const DsRack2PkgRow* rows, size_t n, int max, DsFloorItem* out, uint8_t* group, int* missing)
{
    if (max < 0) max = 0;
    if (max > DS_RACK2_MAX) max = DS_RACK2_MAX;
    int k = 0;
    if (missing) *missing = 0;
    for (int f = 0; f < DS_RACK2_FIRST && k < max; f++)
    {
        const DsRack2PkgRow* hit = NULL;
        for (size_t i = 0; i < n && !hit; i++)
            if (!strcmp(rows[i].name, kDsRack2First[f]) && Usable(&rows[i])) hit = &rows[i];
        if (!hit) { if (missing) (*missing)++; continue; }
        if (Taken(out, k, hit->entity)) continue;
        Put(hit, out, group, k++);
    }
    /* the rest, one group at a time in turn */
    size_t next[3] = {0, 0, 0};
    for (int stuck = 0; k < max && stuck < 3;)
    {
        stuck = 0;
        for (uint8_t g = DS_R2_PRIMARY; g <= DS_R2_GRENADE && k < max; g++)
        {
            while (next[g] < n && (rows[next[g]].group != g || !Usable(&rows[next[g]]) ||
                                   Taken(out, k, rows[next[g]].entity)))
                next[g]++;
            if (next[g] >= n) { stuck++; continue; }
            Put(&rows[next[g]++], out, group, k++);
        }
    }
    return k;
}

int DsRack2Pick(int max, DsFloorItem* out, uint8_t* group, int* missing)
{
    return DsRack2PickFrom(kDsRack2Pkg, DS_RACK2_PKG_COUNT, max, out, group, missing);
}

const DsRack2PkgRow* DsRack2Row(uint64_t entity)
{
    for (size_t i = 0; entity && i < DS_RACK2_PKG_COUNT; i++)
        if (kDsRack2Pkg[i].entity == entity) return &kDsRack2Pkg[i];
    return NULL;
}

void DsRack2Layout(const uint8_t* group, int n, DsFloorSpot* spots)
{
    float back = DS_RACK2_START;
    for (uint8_t g = DS_R2_PRIMARY; g <= DS_R2_GRENADE; g++)
    {
        int count = 0;
        for (int i = 0; i < n; i++) count += group[i] == g;
        if (!count) continue;
        int at = 0;
        for (int i = 0; i < n; i++)
        {
            if (group[i] != g) continue;
            int row = at / DS_RACK2_ROW, col = at % DS_RACK2_ROW;
            int in_row = count - row * DS_RACK2_ROW;
            if (in_row > DS_RACK2_ROW) in_row = DS_RACK2_ROW;
            spots[i].right = (col - (in_row - 1) / 2.0f) * DS_RACK2_STEP;
            spots[i].ahead = -(back + row * DS_RACK2_STEP);
            spots[i].gx = spots[i].gy = 0;
            at++;
        }
        back += ((count + DS_RACK2_ROW - 1) / DS_RACK2_ROW) * DS_RACK2_STEP;
    }
}

int DsRack2MayAsk(int already, int used, int budget) { return already || used < budget; }

void DsRack2SummaryLine(int placed, int total, const int per_group[3], int used, int budget, int over, char* out,
                        size_t size)
{
    snprintf(out, size, "RACK2 placed %d/%d (%d primary, %d secondary, %d grenade): new packages %d/%d, over budget %d",
        placed, total, per_group[0], per_group[1], per_group[2], used, budget, over);
}
