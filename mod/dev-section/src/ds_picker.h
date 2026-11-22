/* The stratagem picker (ship room, STRATAGEMS pad; Frontend proposal 2026-11-14): 4 loadout slots across the top, the
 * stratagem list in group tabs below; click a slot, then a stratagem; the wheel scrolls; Esc closes (the host's).
 * Layout, texts, hits, the list per tab, and the render -> game thread hand-over. No HellForge calls here (offline
 * tests link this file); main.c draws it with HfDraw (render thread) and does the slot write (game thread). */
#ifndef DS_PICKER_H
#define DS_PICKER_H

#include <stddef.h>
#include <stdint.h>
#include "ds_menu.h"  /* DsBox */
#include "ds_picker_slots.h"

#define DS_PICKER_TABS 9         /* the stratagem groups of ds_menu_lists.h (DS_SG_COUNT), then CUSTOM */
#define DS_PICKER_TAB_CUSTOM 8   /* the stratagems mods added (types 150 and up): listed at run time, see below */
#define DS_PICKER_CUSTOM_MAX 256 /* entries of the CUSTOM tab at most (HellForge has room for 1,024 in all) */
#define DS_PICKER_CUSTOM_NAME 48 /* a custom entry's title, cut to this with its 0 */
#define DS_PICKER_CUSTOM_MOD 40  /* the id of the mod that added it, cut to this with its 0 */
#define DS_PICKER_COLUMNS 2
#define DS_PICKER_ROWS 12        /* list rows per column on one page */
#define DS_PICKER_PAGE (DS_PICKER_COLUMNS * DS_PICKER_ROWS)
#define DS_PICKER_MAX_ITEMS 160  /* entries of one tab at most (the list has 149 stratagems in all) */

typedef struct DsPickerLayout
{
    DsBox panel, header;
    float title_x, title_y, hint_x, hint_y;
    DsBox slot[DS_SLOTS];
    DsBox tab[DS_PICKER_TABS];
    DsBox list;                          /* the list area */
    DsBox row[DS_PICKER_PAGE];           /* the visible rows: column 0 top to bottom, then column 1 */
    float status_x, status_y;
} DsPickerLayout;

/* What a click hit. */
typedef enum DsPickerHitKind { DS_HIT_NONE, DS_HIT_SLOT, DS_HIT_TAB, DS_HIT_ROW } DsPickerHitKind;
typedef struct DsPickerHit { DsPickerHitKind kind; int index; } DsPickerHit;

/* The menu's own state (render thread only). */
typedef struct DsPicker
{
    int slot;        /* the slot picked first, -1 none */
    int tab;         /* the group shown */
    int scroll;      /* first visible entry of the tab, in steps of DS_PICKER_ROWS (one column) */
    const char* note; /* why the last click did nothing (static text), NULL none: shown on the status line */
} DsPicker;

/* Texts (Writer (Background) may replace them). */
extern const char* const kDsPickerTitle;
extern const char* const kDsPickerHint;
const char* DsPickerTabName(int tab);   /* "SUPPORT", ..., "MISSION / OTHER", "CUSTOM" */

void DsPickerLayoutFor(float width, DsPickerLayout* out);
DsPickerHit DsPickerHitAt(const DsPickerLayout* l, float x, float y);

/* The stratagems of a tab, in list order (kDsStratagems of ds_menu_lists.h): their count, and entry i's type / name. */
int DsPickerTabCount(int tab);
uint32_t DsPickerTabType(int tab, int i);
const char* DsPickerTabEntryName(int tab, int i);
/* The catalogue name of a StratagemType, a custom entry's title, or NULL (a mod's type the CUSTOM tab has not listed). */
const char* DsPickerTypeName(uint32_t type);

/* Backend's slot rules (strat-slots README): slots stay contiguous (a type 0 ends the code matcher's scan), so a slot
 * is pickable when it is filled (replace) or the first empty one (append, slot == count); the same type in two slots
 * is refused (the matcher takes the first); DsSlotsRefuse (Backend's ds_loadout.c) names the other refused types.
 * Why slot s cannot be picked now, or NULL (count: the slots the game thread last read). */
const char* DsPickerSlotBlocked(int slot, uint32_t count);
/* Why `type` cannot go into `slot` now (the slots as last read), or NULL: drawn greyed with this reason. */
const char* DsPickerEntryBlocked(int slot, uint32_t type);
/* A line under the tabs for tabs whose call-ins are untried on the ship (orbital, eagle, vehicle: Pelican drops), or
 * NULL (Backend: hellpod drops, supply / defensive, are the mapped path). CUSTOM: why it is empty, or what it lists. */
const char* DsPickerTabNote(int tab);

/* ---- the CUSTOM tab (0.2.148; Riggs: "i need to be able to add/choose custom stratagems") ----
 * The stratagems other mods added have no row in ds_menu_lists.h, so the game thread lists them (main.c: HellForge's
 * content list, each one's settings row read back) and the render thread reads the list. Append only, one writer: an
 * entry never changes once it is counted, so a name pointer stays good for the session. */
typedef enum DsCustomState
{
    DS_CUSTOM_PENDING, /* not listed yet */
    DS_CUSTOM_READY,   /* listed (the tab may still be empty: no mod added a stratagem) */
    DS_CUSTOM_OFF      /* picker_custom = 0 in dev_section.cfg */
} DsCustomState;
/* Game thread. 1 when added; 0 when it is there already, not a mod's type (under 150 or over DS_SL_TYPE_MAX), has no
 * title, or the list is full. mod may be NULL. */
int DsPickerCustomAdd(uint32_t type, const char* title, const char* mod);
int DsPickerCustomCount(void);
void DsPickerCustomSetState(DsCustomState s);
DsCustomState DsPickerCustomGetState(void);
/* What a list row shows at its right when it is not blocked: a custom entry's mod id, else NULL. */
const char* DsPickerTabEntryNote(int tab, int i);
/* "PICKER custom: <listed> listed (<new> new), <rows> of <listed> rows read back -> OK|FAIL[ (<why>)]" */
void DsPickerCustomLine(int listed, int added, int rows, const char* why, char* out, size_t size);
void DsPickerCustomClear(void); /* offline tests only: not safe beside a reader */

void DsPickerReset(DsPicker* p);
/* A left click: picks a slot (only a pickable one, else p->note), switches the tab (scroll back to the top), or, with
 * a slot picked, picks a stratagem (only one not blocked, else p->note): then returns 1 with *slot / *type set and
 * keeps the slot picked (to try another). Returns 0 otherwise. */
int DsPickerClick(DsPicker* p, const DsPickerLayout* l, float x, float y, int* slot, uint32_t* type);
/* Wheel notches (+ away from the player = up): scroll the tab one column of rows per notch, kept in range. */
void DsPickerWheel(DsPicker* p, float notches);
/* The tab entry shown in visible row r (0 .. DS_PICKER_PAGE-1), or -1 for an empty row. */
int DsPickerRowEntry(const DsPicker* p, int r);

/* ---- render -> game thread (lock-free) ----
 * The render thread posts a pick (slot, type); the game thread takes it (the last one wins if two came before it
 * looked). The game thread publishes the slots as read and the last result; the render thread reads them to draw. */
void DsPickerPost(int slot, uint32_t type);
int DsPickerTake(int* slot, uint32_t* type);  /* 1 with a pick, 0 none */
void DsPickerPublishSlot(int slot, uint32_t type);
uint32_t DsPickerSlotType(int slot);
void DsPickerPublishCount(uint32_t count);   /* the loadout's slot count (Backend's DsSlots.count) */
uint32_t DsPickerSlotCount(void);
/* The input code of the last stratagem set (from its StratagemDefinition row, game thread): directions 1 up 2 right
 * 3 down 4 left, up to 9. The text: "U U D R" (letters: the game font may lack arrows). */
#define DS_PICKER_CODE_MAX 9
void DsPickerPublishCode(uint32_t type, const uint32_t* dirs, uint32_t n);
int DsPickerCodeText(uint32_t* type, char* out, size_t size); /* 1 with a code for *type, 0 none */
typedef struct DsPickerStatus { int slot; uint32_t type; DsSlotResult result; } DsPickerStatus;
void DsPickerPublishStatus(int slot, uint32_t type, DsSlotResult result);
int DsPickerStatusGet(DsPickerStatus* out);  /* 1 once a pick has been answered */
/* "Slot 2: Orbital Laser - set" (or "... - refused" ...) */
void DsPickerStatusLine(const DsPickerStatus* s, char* out, size_t size);
/* The game-thread log line: "PICKER slot <n>: <old> -> <new>: <result>[ (<why>)]; read back <type> -> OK|FAIL" */
void DsPickerLogLine(int slot, uint32_t old_type, uint32_t new_type, DsSlotResult r, const char* why, uint32_t read_back,
                     char* out, size_t size);

#endif
