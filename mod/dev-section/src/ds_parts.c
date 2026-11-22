#include <stdio.h>
#include "ds_parts.h"

static const char* const kNames[DS_PART_COUNT] = {"auto_route", "god_mode", "freeze_timer", "enemies_off",
    "strat_free", "floor_items", "ship_wield", "auto_launch", "platform", "menu_stratagem", "menu_autoopen", "menu_pads", "ship_keys", "ship_posture"};

const char* DsPartName(DsPartId id) { return (unsigned)id < DS_PART_COUNT ? kNames[id] : "?"; }

int DsPartEnabled(const DsSettings* s, DsPartId id)
{
    switch (id)
    {
    case DS_PART_AUTO_ROUTE: return s->auto_route;
    case DS_PART_GOD_MODE: return s->god_mode;
    case DS_PART_FREEZE_TIMER: return s->freeze_timer;
    case DS_PART_ENEMIES_OFF: return s->enemies_off;
    case DS_PART_STRAT_FREE: return s->strat_free;
    case DS_PART_FLOOR_ITEMS: return s->floor_items;
    case DS_PART_SHIP_WIELD: return s->ship_wield;
    case DS_PART_AUTO_LAUNCH: return s->auto_launch;
    case DS_PART_PLATFORM: return s->platform;
    case DS_PART_MENU_STRATAGEM: return s->menu_stratagem;
    case DS_PART_MENU_AUTOOPEN: return s->menu_autoopen;
    case DS_PART_MENU_PADS: return s->menu_pads;
    case DS_PART_SHIP_KEYS: return s->ship_keys;
    case DS_PART_SHIP_POSTURE: return s->ship_posture;
    default: return 0;
    }
}

void DsPartLine(const DsPart* p, char* out, size_t size)
{
    if (p->state == DS_OK) snprintf(out, size, "part %s: started", p->name); /* 0.2.153w7o: started, not read back */
    else if (p->state == DS_FAIL) snprintf(out, size, "part %s: FAIL (%s)", p->name, p->why ? p->why : "unknown");
    else snprintf(out, size, "part %s: OFF (cfg)", p->name);
}
