/* strat_free: which stratagem rows to free, the log line, and the in-mission read-back. No HellForge calls here
 * (offline tests link this file); main.c does the set_live / get_live / read calls on HfStratagemSettings
 * (StratagemDefinition rows, by stratagem type) and on the local player's loadout record. */
#ifndef DS_STRAT_H
#define DS_STRAT_H

#include <stddef.h>
#include <stdint.h>

/* Types 1..149 are the game's (hellforge_content.h), 150 and up mods' (add_stratagem: room for 1024). Every row that
 * get_live can read is freed, so the 4 the player brings are covered without reading the loadout. */
#define DS_STRAT_TYPE_FIRST 1u
#define DS_STRAT_TYPE_LAST (150u + 1024u - 1u)
#define DS_STRAT_MOD_FIRST 150u
#define DS_STRAT_COOLDOWN 1.0f /* seconds (lead 2026-11-13: 1 s, nobody has seen the game at 0) */
#define DS_STRAT_USES_UNLIMITED 0xFFFFFFFFu
/* HfStratagemSettings.linked_type (+0xC8, HD2Runtime's "rearm pool" +200): 49 (Eagle Rearm) on the Eagle rows. There
 * `uses` is uses per rearm, and an unlimited count stops the automatic rearm (HD2Runtime stratagem-uses.md,
 * REARM_POOL_UNLIMITED), so strat_free leaves their uses alone and only shortens the cooldown. */
#define DS_STRAT_POOL_EAGLE_REARM 49u

typedef struct DsStratResult
{
    uint32_t rows;          /* rows found (get_live read the cooldown) */
    uint32_t mod_rows;      /* of them, types >= DS_STRAT_MOD_FIRST */
    uint32_t cooldown;      /* cooldown set to DS_STRAT_COOLDOWN */
    uint32_t uses;          /* uses set to unlimited */
    uint32_t pool_kept;     /* Eagle-pool rows whose uses were left alone */
    uint32_t refused;       /* set_live refusals */
    char why[120];          /* the first refusal's reason (last_log) */
} DsStratResult;

/* "STRAT free: N rows ..." / "STRAT refused: ..." for a pass that found rows. */
void DsStratLine(const DsStratResult* r, char* out, size_t size);
/* 1 when the pass freed at least one row (cooldown and uses both set). */
int DsStratFreed(const DsStratResult* r);
/* 1 when strat_free sets this row's uses (0 for an Eagle-pool row). */
int DsStratSetsUses(uint32_t linked_type);

/* ---- the read-back (in a mission) ----------------------------------------------------------------------------------
 * The local player's loadout (PlayerHistory, hellforge_globals.h: records of 0x1690 bytes, peer id at +0; a loadout
 * at +0x38 and its loaded copy at +0xA28, each with stratagem slots of 0x30 bytes at +0x188, type at +0, count at
 * +0x788). Only the slot's type is named by the SDK; the rest of its 0x30 bytes is unknown, so the check scans them for
 * the row's values and the tracker logs every dword that changes (a call shows which ones are uses left and cooldown). */
#define DS_PH_RECORD 0x1690u
#define DS_PH_RECORDS_MAX 32u      /* 0x2D200 / 0x1690 */
#define DS_PH_COUNT 0x2D200u
#define DS_PH_LOADOUT 0x38u
#define DS_PH_LOADED 0xA28u
#define DS_PH_SLOTS 0x188u
#define DS_PH_SLOT_SIZE 0x30u
#define DS_PH_SLOT_COUNT 0x788u
#define DS_PH_SLOTS_MAX 16u
#define DS_SLOT_WORDS (DS_PH_SLOT_SIZE / 4u)

/* A row as get_live read it in the mission. */
typedef struct DsStratRow
{
    uint32_t type;
    int read;                         /* get_live answered for cooldown and uses */
    float cooldown_now, cooldown_base;
    uint32_t uses_now, uses_base;
    uint32_t linked_type;
} DsStratRow;

typedef enum DsCheckVerdict { DS_CHECK_OK, DS_CHECK_SUSPECT, DS_CHECK_FAIL } DsCheckVerdict;

typedef struct DsStratCheck
{
    DsCheckVerdict verdict;
    int cd_want_at, cd_base_at;       /* first slot dword holding the wanted / the base cooldown's bits, -1 none */
    int uses_want_at, uses_base_at;   /* the same for uses (a finite base only) */
    const char* why;                  /* static text */
} DsStratCheck;

/* Checks one loadout slot: the row must hold 1 s, or a shorter cooldown (editor-owned, 0.2.136: OK with "editor-owned"),
 * and (unless Eagle pool) unlimited uses -> else FAIL; a slot dword with
 * the row's base cooldown bits or finite base uses and none with ours -> SUSPECT (the mission may use a copy made from
 * the old values; a dword can match by chance, so not FAIL); otherwise OK. slot may be NULL (not readable). */
void DsStratCheckSlot(const DsStratRow* row, const uint32_t* slot, uint32_t words, DsStratCheck* out);
/* "STRAT check: type <t> slot <i> cooldown=<now> (base <b>) uses=<now> (base <b>) -> OK|SUSPECT|FAIL (<why>)" */
void DsStratCheckLine(const DsStratRow* row, const DsStratCheck* c, uint32_t slot, char* out, size_t size);
/* The first dword at or after `from` that differs between a and b, or -1. */
int DsSlotDiff(const uint32_t* a, const uint32_t* b, uint32_t words, uint32_t from);

#endif
