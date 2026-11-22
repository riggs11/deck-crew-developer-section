#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "ds_picker.h"
#include "ds_menu_lists.h" /* defines static arrays (a second copy beside ds_floor.c's; read only) */
#include "ds_loadout.h"    /* Backend's strat-slots: DsSlotsRefuse (pure) */

_Static_assert(DS_SG_COUNT + 1 == DS_PICKER_TABS && DS_SG_COUNT == DS_PICKER_TAB_CUSTOM,
    "a tab per stratagem group of ds_menu_lists.h, then CUSTOM");

const char* const kDsPickerTitle = "STRATAGEMS";
const char* const kDsPickerHint = "Click a slot, then a stratagem. Wheel scrolls. Esc closes.";

const char* DsPickerTabName(int tab)
{
    if (tab == DS_PICKER_TAB_CUSTOM) return "CUSTOM";
    return tab >= 0 && tab < DS_SG_COUNT ? kDsStratagemGroupNames[tab] : "?";
}

/* Panel 1400 x 840 units, centred. Header 64; slots 4 x (320 x 96); tabs 9 x 52; list 2 columns x 12 rows of 34. */
void DsPickerLayoutFor(float width, DsPickerLayout* out)
{
    const float pw = 1400, ph = 840, pad = 28, hh = 64, sh = 96, th = 52, rh = 34, gap = 16;
    float x0 = (width - pw) / 2, y0 = (1080 - ph) / 2;
    memset(out, 0, sizeof *out);
    out->panel = (DsBox){x0, y0, x0 + pw, y0 + ph};
    out->header = (DsBox){x0, y0, x0 + pw, y0 + hh};
    out->title_x = x0 + pad;
    out->title_y = y0 + hh / 2;
    float sy = y0 + hh + pad, sw = (pw - 2 * pad - (DS_SLOTS - 1) * gap) / DS_SLOTS;
    for (int i = 0; i < DS_SLOTS; i++)
    {
        float sx = x0 + pad + i * (sw + gap);
        out->slot[i] = (DsBox){sx, sy, sx + sw, sy + sh};
    }
    float ty = sy + sh + pad, tw = (pw - 2 * pad - (DS_PICKER_TABS - 1) * 8) / DS_PICKER_TABS;
    for (int i = 0; i < DS_PICKER_TABS; i++)
    {
        float tx = x0 + pad + i * (tw + 8);
        out->tab[i] = (DsBox){tx, ty, tx + tw, ty + th};
    }
    float ly = ty + th + gap;
    out->list = (DsBox){x0 + pad, ly, x0 + pw - pad, ly + DS_PICKER_ROWS * rh};
    float cw = (out->list.x1 - out->list.x0 - gap) / DS_PICKER_COLUMNS;
    for (int c = 0; c < DS_PICKER_COLUMNS; c++)
        for (int r = 0; r < DS_PICKER_ROWS; r++)
        {
            float rx = out->list.x0 + c * (cw + gap), ry = ly + r * rh;
            out->row[c * DS_PICKER_ROWS + r] = (DsBox){rx, ry, rx + cw, ry + rh - 2};
        }
    out->status_x = x0 + pad;
    out->status_y = out->list.y1 + 36;
    out->hint_x = x0 + pw - pad;
    out->hint_y = y0 + ph - 26;
}

static int In(const DsBox* b, float x, float y) { return x >= b->x0 && x < b->x1 && y >= b->y0 && y < b->y1; }

DsPickerHit DsPickerHitAt(const DsPickerLayout* l, float x, float y)
{
    for (int i = 0; i < DS_SLOTS; i++) if (In(&l->slot[i], x, y)) return (DsPickerHit){DS_HIT_SLOT, i};
    for (int i = 0; i < DS_PICKER_TABS; i++) if (In(&l->tab[i], x, y)) return (DsPickerHit){DS_HIT_TAB, i};
    for (int i = 0; i < DS_PICKER_PAGE; i++) if (In(&l->row[i], x, y)) return (DsPickerHit){DS_HIT_ROW, i};
    return (DsPickerHit){DS_HIT_NONE, -1};
}

/* the list's rows per tab, built once (the list is constant) */
static int16_t g_tab_rows[DS_SG_COUNT][DS_PICKER_MAX_ITEMS];
static int g_tab_count[DS_SG_COUNT];
static atomic_int g_built;

static void Build(void)
{
    if (atomic_load(&g_built)) return;
    memset(g_tab_count, 0, sizeof g_tab_count);
    for (unsigned i = 0; i < DS_STRATAGEM_COUNT; i++)
    {
        int t = kDsStratagems[i].group;
        if (t < 0 || t >= DS_SG_COUNT || g_tab_count[t] >= DS_PICKER_MAX_ITEMS) continue;
        g_tab_rows[t][g_tab_count[t]++] = (int16_t)i;
    }
    atomic_store(&g_built, 1);
}

/* the CUSTOM tab: written by the game thread (an entry first, then the count), read by the render thread */
static struct { uint32_t type; char name[DS_PICKER_CUSTOM_NAME]; char mod[DS_PICKER_CUSTOM_MOD]; } g_custom[DS_PICKER_CUSTOM_MAX];
static atomic_int g_custom_count;
static atomic_int g_custom_state;

int DsPickerCustomCount(void) { return atomic_load(&g_custom_count); }
void DsPickerCustomSetState(DsCustomState s) { atomic_store(&g_custom_state, (int)s); }
DsCustomState DsPickerCustomGetState(void) { return (DsCustomState)atomic_load(&g_custom_state); }

int DsPickerCustomAdd(uint32_t type, const char* title, const char* mod)
{
    int n = atomic_load(&g_custom_count);
    if (type < 150u || type > DS_SL_TYPE_MAX || !title || !title[0] || n >= DS_PICKER_CUSTOM_MAX) return 0;
    for (int i = 0; i < n; i++)
        if (g_custom[i].type == type) return 0;
    g_custom[n].type = type;
    snprintf(g_custom[n].name, sizeof g_custom[n].name, "%s", title);
    snprintf(g_custom[n].mod, sizeof g_custom[n].mod, "%s", mod ? mod : "");
    atomic_store(&g_custom_count, n + 1);
    return 1;
}

void DsPickerCustomClear(void)
{
    atomic_store(&g_custom_count, 0);
    atomic_store(&g_custom_state, (int)DS_CUSTOM_PENDING);
}

void DsPickerCustomLine(int listed, int added, int rows, const char* why, char* out, size_t size)
{
    snprintf(out, size, "PICKER custom: %d listed (%d new), %d of %d rows read back -> %s%s%s%s", listed, added, rows,
        listed, rows == listed && !why ? "OK" : "FAIL", why ? " (" : "", why ? why : "", why ? ")" : "");
}

int DsPickerTabCount(int tab)
{
    if (tab == DS_PICKER_TAB_CUSTOM) return DsPickerCustomCount();
    Build();
    return tab >= 0 && tab < DS_SG_COUNT ? g_tab_count[tab] : 0;
}

uint32_t DsPickerTabType(int tab, int i)
{
    if (i < 0 || i >= DsPickerTabCount(tab)) return 0;
    if (tab == DS_PICKER_TAB_CUSTOM) return g_custom[i].type;
    return kDsStratagems[g_tab_rows[tab][i]].id;
}

const char* DsPickerTabEntryName(int tab, int i)
{
    if (i < 0 || i >= DsPickerTabCount(tab)) return NULL;
    if (tab == DS_PICKER_TAB_CUSTOM) return g_custom[i].name;
    return kDsStratagems[g_tab_rows[tab][i]].name;
}

const char* DsPickerTabEntryNote(int tab, int i)
{
    if (tab != DS_PICKER_TAB_CUSTOM || i < 0 || i >= DsPickerCustomCount() || !g_custom[i].mod[0]) return NULL;
    return g_custom[i].mod;
}

const char* DsPickerTypeName(uint32_t type)
{
    for (unsigned i = 0; type && i < DS_STRATAGEM_COUNT; i++)
        if (kDsStratagems[i].id == type) return kDsStratagems[i].name;
    for (int i = 0, n = DsPickerCustomCount(); type && i < n; i++)
        if (g_custom[i].type == type) return g_custom[i].name;
    return NULL;
}

void DsPickerReset(DsPicker* p)
{
    p->slot = -1;
    p->tab = 0;
    p->scroll = 0;
    p->note = NULL;
}

const char* DsPickerSlotBlocked(int slot, uint32_t count)
{
    if (slot < 0 || slot >= DS_SLOTS) return "no such slot";
    if ((uint32_t)slot > count) return "fill the slots in order: pick the first empty one";
    return NULL;
}

const char* DsPickerEntryBlocked(int slot, uint32_t type)
{
    const char* refused = DsSlotsRefuse(type);
    if (refused) return refused;
    for (int i = 0; i < DS_SLOTS && (uint32_t)i < DsPickerSlotCount(); i++)
        if (i != slot && DsPickerSlotType(i) == type) return "already in another slot";
    return NULL;
}

const char* DsPickerTabNote(int tab)
{
    if (tab == DS_PICKER_TAB_CUSTOM)
    {
        DsCustomState s = DsPickerCustomGetState();
        if (s == DS_CUSTOM_OFF) return "Off: picker_custom = 0 in dev_section.cfg.";
        if (DsPickerCustomCount()) return "Added by mods. On the ship only their Pelican drops are tested.";
        return s == DS_CUSTOM_READY ? "No custom stratagems loaded: turn on a mod that adds one."
                                    : "Looking for custom stratagems...";
    }
    if (tab == DS_SG_ORBITAL || tab == DS_SG_EAGLE || tab == DS_SG_VEHICLE)
        return "Untried on the ship: these call-ins may not arrive. Hellpod drops are the tested path.";
    return NULL;
}

int DsPickerRowEntry(const DsPicker* p, int r)
{
    if (r < 0 || r >= DS_PICKER_PAGE) return -1;
    int e = p->scroll + r;
    return e < DsPickerTabCount(p->tab) ? e : -1;
}

int DsPickerClick(DsPicker* p, const DsPickerLayout* l, float x, float y, int* slot, uint32_t* type)
{
    DsPickerHit h = DsPickerHitAt(l, x, y);
    if (h.kind == DS_HIT_SLOT)
    {
        p->note = DsPickerSlotBlocked(h.index, DsPickerSlotCount());
        if (!p->note) p->slot = h.index;
        return 0;
    }
    if (h.kind == DS_HIT_TAB) { p->tab = h.index; p->scroll = 0; p->note = NULL; return 0; }
    if (h.kind != DS_HIT_ROW) return 0;
    int e = DsPickerRowEntry(p, h.index);
    if (e < 0) return 0;
    if (p->slot < 0) { p->note = "pick a slot first"; return 0; }
    uint32_t t = DsPickerTabType(p->tab, e);
    p->note = DsPickerEntryBlocked(p->slot, t);
    if (p->note || !t) return 0;
    *slot = p->slot;
    *type = t;
    return 1;
}

void DsPickerWheel(DsPicker* p, float notches)
{
    int steps = (int)(notches > 0 ? notches + 0.5f : notches - 0.5f);
    int count = DsPickerTabCount(p->tab);
    int last = count > DS_PICKER_PAGE ? ((count - DS_PICKER_PAGE + DS_PICKER_ROWS - 1) / DS_PICKER_ROWS) * DS_PICKER_ROWS : 0;
    p->scroll -= steps * DS_PICKER_ROWS; /* away from the player = up the list */
    if (p->scroll > last) p->scroll = last;
    if (p->scroll < 0) p->scroll = 0;
}

/* pick: bit 63 set = present; bits 32..39 the slot, 0..31 the type */
static atomic_ullong g_pick;
static atomic_uint g_slots[DS_SLOTS];
static atomic_ullong g_status; /* bit 63 present; 56..62 result; 32..39 slot; 0..31 type */

void DsPickerPost(int slot, uint32_t type)
{
    atomic_store(&g_pick, (1ull << 63) | ((uint64_t)(slot & 0xFF) << 32) | type);
}

int DsPickerTake(int* slot, uint32_t* type)
{
    uint64_t v = atomic_exchange(&g_pick, 0ull);
    if (!(v >> 63)) return 0;
    *slot = (int)((v >> 32) & 0xFF);
    *type = (uint32_t)v;
    return 1;
}

void DsPickerPublishSlot(int slot, uint32_t type)
{
    if (slot >= 0 && slot < DS_SLOTS) atomic_store(&g_slots[slot], type);
}

uint32_t DsPickerSlotType(int slot) { return slot >= 0 && slot < DS_SLOTS ? atomic_load(&g_slots[slot]) : 0; }

static atomic_uint g_count;
void DsPickerPublishCount(uint32_t count) { atomic_store(&g_count, count); }
uint32_t DsPickerSlotCount(void) { return atomic_load(&g_count); }

/* code: bits 0..3 the count, then 3 bits a direction (1..4), 9 at most = 31 bits; the type beside it */
static atomic_ullong g_code; /* bit 63 present; 32..62 the type (31 bits); 0..31 the packed code */

void DsPickerPublishCode(uint32_t type, const uint32_t* dirs, uint32_t n)
{
    if (n > DS_PICKER_CODE_MAX) n = DS_PICKER_CODE_MAX;
    uint32_t packed = n;
    for (uint32_t i = 0; i < n; i++) packed |= (dirs[i] & 7u) << (4 + 3 * i);
    atomic_store(&g_code, (1ull << 63) | ((uint64_t)(type & 0x7FFFFFFFu) << 32) | packed);
}

int DsPickerCodeText(uint32_t* type, char* out, size_t size)
{
    uint64_t v = atomic_load(&g_code);
    if (!(v >> 63) || !size) return 0;
    uint32_t packed = (uint32_t)v, n = packed & 15u;
    *type = (uint32_t)(v >> 32) & 0x7FFFFFFFu;
    static const char kDir[] = "?URDL";
    size_t at = 0;
    for (uint32_t i = 0; i < n && at + 2 < size; i++)
    {
        uint32_t d = (packed >> (4 + 3 * i)) & 7u;
        if (i) out[at++] = ' ';
        out[at++] = kDir[d <= 4 ? d : 0];
    }
    out[at] = 0;
    return n > 0;
}

void DsPickerPublishStatus(int slot, uint32_t type, DsSlotResult result)
{
    atomic_store(&g_status, (1ull << 63) | ((uint64_t)(result & 0x7F) << 56) | ((uint64_t)(slot & 0xFF) << 32) | type);
}

int DsPickerStatusGet(DsPickerStatus* out)
{
    uint64_t v = atomic_load(&g_status);
    if (!(v >> 63)) return 0;
    out->result = (DsSlotResult)((v >> 56) & 0x7F);
    out->slot = (int)((v >> 32) & 0xFF);
    out->type = (uint32_t)v;
    return 1;
}

static const char* NameOr(uint32_t type, char* buf, size_t size)
{
    const char* n = DsPickerTypeName(type);
    if (n) return n;
    if (type == DS_SLOT_EMPTY) return "empty";
    snprintf(buf, size, "type %u", type);
    return buf;
}

void DsPickerStatusLine(const DsPickerStatus* s, char* out, size_t size)
{
    char b[24];
    snprintf(out, size, "Slot %d: %s - %s", s->slot + 1, NameOr(s->type, b, sizeof b), DsSlotResultText(s->result));
}

void DsPickerLogLine(int slot, uint32_t old_type, uint32_t new_type, DsSlotResult r, const char* why, uint32_t read_back,
                     char* out, size_t size)
{
    char a[24], b[24], c[24];
    snprintf(out, size, "PICKER slot %d: %s -> %s: %s%s%s%s; read back %s -> %s", slot + 1, NameOr(old_type, a, sizeof a),
        NameOr(new_type, b, sizeof b), DsSlotResultText(r), why ? " (" : "", why ? why : "", why ? ")" : "",
        NameOr(read_back, c, sizeof c), r == DS_SLOT_SET && read_back == new_type ? "OK" : "FAIL");
}
