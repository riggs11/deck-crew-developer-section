/* The mod's parts: each has a cfg switch and one OK / FAIL / OFF line in the log at init.
 * No HellForge calls here (offline tests link this file). */
#ifndef DS_PARTS_H
#define DS_PARTS_H

#include <stddef.h>
#include "ds_settings.h"

typedef enum DsPartId { DS_PART_AUTO_ROUTE, DS_PART_GOD_MODE, DS_PART_FREEZE_TIMER, DS_PART_ENEMIES_OFF,
    DS_PART_STRAT_FREE, DS_PART_FLOOR_ITEMS, DS_PART_SHIP_WIELD, DS_PART_AUTO_LAUNCH, DS_PART_PLATFORM, DS_PART_MENU_STRATAGEM, DS_PART_MENU_AUTOOPEN, DS_PART_MENU_PADS, DS_PART_SHIP_KEYS, DS_PART_SHIP_POSTURE, DS_PART_COUNT } DsPartId;
typedef enum DsPartState { DS_OFF, DS_OK, DS_FAIL } DsPartState;

typedef struct DsPart
{
    const char* name;  /* the cfg key and the name in the log */
    DsPartState state;
    const char* why;   /* FAIL reason (static text) */
} DsPart;

const char* DsPartName(DsPartId id);
int DsPartEnabled(const DsSettings* s, DsPartId id);
/* "part <name>: OK" / "part <name>: FAIL (<why>)" / "part <name>: OFF (cfg)" into out. */
void DsPartLine(const DsPart* p, char* out, size_t size);

#endif
