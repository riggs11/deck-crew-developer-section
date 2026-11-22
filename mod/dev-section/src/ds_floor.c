#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ds_floor.h"
#include "ds_menu_lists.h" /* defines static arrays: include it from this file only */

const char* const kDsFloorRackSupport[DS_FLOOR_RACK_SUPPORT] = {"MG-43 Machine Gun", "M-105 Stalwart",
    "AC-8 Autocannon", "GR-8 Recoilless Rifle", "EAT-17 Expendable Anti-Tank", "LAS-99 Quasar Cannon",
    "RS-422 Railgun", "LAS-98 Laser Cannon", "GL-21 Grenade Launcher", "FLAM-40 Flamethrower", "FAF-14 Spear",
    "APW-1 Anti-Materiel Rifle"};
const char* const kDsFloorRackBackpack[DS_FLOOR_RACK_BACKPACK] = {"B-1 Supply Pack", "LIFT-850 Jump Pack",
    "SH-32 Shield Generator Pack", "AX/AR-23 \"Guard Dog\""};

static int GroupOf(DsFloorKind k) { return k == DS_FLOOR_SUPPORT ? DS_WG_SUPPORT : DS_WG_BACKPACK; }

/* A row the floor can spawn: in group g, named, with an entity resource. */
static int Usable(const DsMenuEntry* e, int g) { return e->group == g && e->name && e->entity; }

/* Letters and digits only, lower case: "AX/AR-23 \"Guard Dog\"" == "AX/AR-23 Guard Dog". */
static int SameLoose(const char* a, const char* b)
{
    for (;;)
    {
        while (*a && !((*a >= '0' && *a <= '9') || (*a >= 'a' && *a <= 'z') || (*a >= 'A' && *a <= 'Z'))) a++;
        while (*b && !((*b >= '0' && *b <= '9') || (*b >= 'a' && *b <= 'z') || (*b >= 'A' && *b <= 'Z'))) b++;
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a - 'A' + 'a') : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b - 'A' + 'a') : *b;
        if (ca != cb) return 0;
        if (!ca) return 1;
        a++, b++;
    }
}

/* Row index in list of the name within group g, or -1: an exact match first, then a loose one. */
static int Find(const DsMenuEntry* list, size_t n, int g, const char* name)
{
    for (size_t i = 0; i < n; i++)
        if (Usable(&list[i], g) && !strcmp(list[i].name, name)) return (int)i;
    for (size_t i = 0; i < n; i++)
        if (Usable(&list[i], g) && SameLoose(list[i].name, name)) return (int)i;
    return -1;
}

typedef struct Picker
{
    const DsMenuEntry* list;
    size_t n;
    unsigned char used[256]; /* by list row (the generated list has 165) */
    unsigned char wanted[256];
    DsFloorItem* out;
    int count, max;
} Picker;

static void Take(Picker* p, int row, DsFloorKind k, const char* wanted)
{
    if (p->count >= p->max || row < 0) return;
    p->used[row] = 1;
    DsFloorItem* it = &p->out[p->count++];
    it->entity = p->list[row].entity;
    it->id = p->list[row].id;
    it->kind = k;
    it->name = p->list[row].name;
    it->wanted = wanted;
}

static void TakeWanted(Picker* p, const char* name, DsFloorKind k)
{
    int row = Find(p->list, p->n, GroupOf(k), name);
    if (row >= 0 && !p->used[row]) { Take(p, row, k, NULL); return; }
    for (size_t i = 0; i < p->n; i++)
        if (Usable(&p->list[i], GroupOf(k)) && !p->used[i] && !p->wanted[i]) { Take(p, (int)i, k, name); return; }
}

static void TakeRest(Picker* p, DsFloorKind k)
{
    for (size_t i = 0; i < p->n; i++)
        if (Usable(&p->list[i], GroupOf(k)) && !p->used[i]) Take(p, (int)i, k, NULL);
}

int DsFloorPickFrom(const struct DsMenuEntry* list, size_t n, const char* const* support, size_t ns,
                    const char* const* backpack, size_t nb, int max, DsFloorItem* out)
{
    Picker p;
    memset(&p, 0, sizeof p);
    p.list = list;
    p.n = n < sizeof p.used ? n : sizeof p.used;
    p.out = out;
    p.max = max < 0 ? 0 : max > DS_FLOOR_MAX ? DS_FLOOR_MAX : max;
    for (size_t i = 0; i < ns; i++)
    {
        int row = Find(p.list, p.n, DS_WG_SUPPORT, support[i]);
        if (row >= 0) p.wanted[row] = 1;
    }
    for (size_t i = 0; i < nb; i++)
    {
        int row = Find(p.list, p.n, DS_WG_BACKPACK, backpack[i]);
        if (row >= 0) p.wanted[row] = 1;
    }
    for (size_t i = 0; i < ns; i++) TakeWanted(&p, support[i], DS_FLOOR_SUPPORT);
    for (size_t i = 0; i < nb; i++) TakeWanted(&p, backpack[i], DS_FLOOR_BACKPACK);
    TakeRest(&p, DS_FLOOR_SUPPORT);
    TakeRest(&p, DS_FLOOR_BACKPACK);
    return p.count;
}

int DsFloorPick(int max, DsFloorItem* out)
{
    return DsFloorPickFrom(kDsWeapons, DS_WEAPON_COUNT, kDsFloorRackSupport, DS_FLOOR_RACK_SUPPORT,
                           kDsFloorRackBackpack, DS_FLOOR_RACK_BACKPACK, max, out);
}

/* Lays out the k items of one group from row ahead0; returns the ahead of its last row. */
static float LayoutGroup(const DsFloorItem* items, int n, DsFloorKind kind, float ahead0, DsFloorSpot* spots)
{
    int k = 0;
    for (int i = 0; i < n; i++) k += items[i].kind == kind;
    float last = ahead0;
    for (int i = 0, j = 0; i < n; i++)
    {
        if (items[i].kind != kind) continue;
        int row = j / DS_FLOOR_ROW, col = j % DS_FLOOR_ROW;
        int in_row = k - row * DS_FLOOR_ROW < DS_FLOOR_ROW ? k - row * DS_FLOOR_ROW : DS_FLOOR_ROW;
        spots[i].right = ((float)col - (float)(in_row - 1) / 2.0f) * DS_FLOOR_STEP;
        spots[i].ahead = last = ahead0 + (float)row * DS_FLOOR_STEP;
        spots[i].gx = spots[i].gy = 0;
        j++;
    }
    return last;
}

void DsFloorLayout(const DsFloorItem* items, int n, DsFloorSpot* spots)
{
    int support = 0;
    for (int i = 0; i < n; i++) support += items[i].kind == DS_FLOOR_SUPPORT;
    float last = LayoutGroup(items, n, DS_FLOOR_SUPPORT, DS_FLOOR_START, spots);
    LayoutGroup(items, n, DS_FLOOR_BACKPACK, support ? last + DS_FLOOR_GAP : DS_FLOOR_START, spots);
}

void DsFloorPlaceDir(DsFloorSpot* spots, int n, float ox, float oy, float fx, float fy)
{
    float len = sqrtf(fx * fx + fy * fy);
    if (!(len > 1e-6f)) { fx = 0; fy = 1; len = 1; }
    fx /= len, fy /= len;
    for (int i = 0; i < n; i++)
    {
        spots[i].gx = ox + fx * spots[i].ahead + fy * spots[i].right;
        spots[i].gy = oy + fy * spots[i].ahead - fx * spots[i].right;
    }
}

void DsFloorPlace(DsFloorSpot* spots, int n, float ox, float oy, float yaw)
{
    DsFloorPlaceDir(spots, n, ox, oy, sinf(yaw), cosf(yaw));
}

static const char* PkgText(DsFloorPkg p)
{
    return p == DS_PKG_RESIDENT ? "resident" : p == DS_PKG_LOADED ? "loaded" : "refused";
}

void DsFloorItemLine(const DsFloorItem* it, DsFloorPkg pkg, int placed, uint32_t entity, const char* why, char* out,
                     size_t size)
{
    if (placed) snprintf(out, size, "ITEM %s pkg=%s -> entity %u", it->name, PkgText(pkg), (unsigned)entity);
    else snprintf(out, size, "ITEM %s pkg=%s -> skipped (%s)", it->name, PkgText(pkg), why ? why : "unknown");
}

void DsFloorSwapLine(const DsFloorItem* it, char* out, size_t size)
{
    if (it->wanted) snprintf(out, size, "ITEM swap: %s not in the list -> %s", it->wanted, it->name);
    else if (size) out[0] = 0;
}

void DsFloorSummaryLine(int placed, int total, char* out, size_t size)
{
    snprintf(out, size, "ITEMS placed %d/%d", placed, total);
}

size_t DsWeaponCount(void) { return sizeof kDsWeapons / sizeof kDsWeapons[0]; }

int DsWeaponAt(size_t i, uint64_t* entity, const char** name)
{
    if (i >= DsWeaponCount()) return 0;
    *entity = kDsWeapons[i].entity;
    *name = kDsWeapons[i].name;
    return 1;
}
