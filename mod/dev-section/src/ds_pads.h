/* menu_pads: walk-on pads on the dev room's platform that open ship menus (Writer's build order,
 * writing/build-order-menu-pads.md). The pad squares, the dwell / re-arm rule and the log text.
 * No HellForge calls here (offline tests link this file). */
#ifndef DS_PADS_H
#define DS_PADS_H

#include <stddef.h>
#include <stdint.h>

#define DS_PAD_COUNT 4
#define DS_PAD_HALF 1.9925f /* a pad is 3.985 m square (2 x 2 tiles of 1.993 m): half its side */
#define DS_PAD_DWELL 0.5f  /* s inside before it opens */
#define DS_PAD_REARM 0.5f  /* s outside before it can open again */
#define DS_PAD_HELLPOD 14   /* presenter of the HELLPOD pad: opens only with a mission picked */

typedef struct DsPad
{
    const char* name;  /* ARMORY / STRATAGEMS / WAR TABLE / HELLPOD */
    int32_t presenter; /* the menu presenter id: 5 Armory, 15 Hologram, 14 the hellpod's loadout; 0 = the mod's own
                        * stratagem picker */
    float cx, cy;      /* centre, metres from the platform centre (the teleport target); +y = the facing */
} DsPad;

/* The three pads: the Modeler's centres (2026-11-14) for the pad section in platform cell (2,3), centred at
 * (-9.963, -7.970), not turned (model/MODEL-NOTES.md "Pad section"). */
extern const DsPad kDsPads[DS_PAD_COUNT];

/* 1 when (x, y), metres from the platform centre, is on the pad. */
int DsPadInside(const DsPad* pad, float x, float y);

typedef enum DsPadEvent { DS_PAD_NONE, DS_PAD_OPEN } DsPadEvent;
typedef struct DsPadState
{
    float inside;  /* s continuously inside */
    float outside; /* s continuously outside */
    int armed;     /* 1: may open; 0 after an open, until DS_PAD_REARM s outside */
} DsPadState;

void DsPadReset(DsPadState* s);
/* One tick: inside the square or not, dt seconds, and whether a menu is open now (then nothing opens). Returns
 * DS_PAD_OPEN once when the pad should open its menu: DS_PAD_DWELL s inside, armed, no menu open. */
DsPadEvent DsPadStep(DsPadState* s, int inside, float dt, int menu_open);

/* The presenter on top of a manager's stack: ids at stack[0..count), the top is the last. -1 when count is 0 or
 * more than max (not a stack we understand). */
int32_t DsPadTop(const uint32_t* stack, uint32_t count, uint32_t max);

#endif
