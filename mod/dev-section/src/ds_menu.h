/* The Dev Terminal menu (Stage 1): layout, texts, mouse hits and the render -> game thread mailbox.
 * No HellForge calls here (offline tests link this file); main.c draws it with HfDraw and acts on the picks. */
#ifndef DS_MENU_H
#define DS_MENU_H

#include <stdint.h>

/* What the player asked for, as bits: the render thread posts them, the game thread takes them. */
#define DS_ACT_HEAL 1u  /* full heal + mend every limb */
#define DS_ACT_CLOSE 2u /* close the menu */

/* What the last heal did, for the menu's status line (game thread writes, render thread reads). */
typedef enum DsMenuStatus { DS_STATUS_NONE, DS_STATUS_HEALED, DS_STATUS_HEAL_FAILED } DsMenuStatus;

typedef enum DsButton { DS_BUTTON_HEAL, DS_BUTTON_CLOSE, DS_BUTTON_COUNT } DsButton;

typedef struct DsBox
{
    float x0, y0, x1, y1;
} DsBox;

/* The menu in screen units (1080 high, `width` wide), centred. */
typedef struct DsMenuLayout
{
    DsBox panel;
    DsBox header;                   /* the hazard-yellow bar with the title */
    float title_x, title_y;         /* left-aligned title, its centre line */
    float status_x, status_y;       /* the status line under the buttons */
    float hint_x, hint_y;           /* "Esc closes" at the panel's bottom right */
    DsBox button[DS_BUTTON_COUNT];
} DsMenuLayout;

/* Texts in one place (Writer (Background) may replace them). */
extern const char* const kDsMenuTitle;
extern const char* const kDsMenuHint;
const char* DsButtonLabel(DsButton b);
const char* DsStatusText(DsMenuStatus s); /* NULL for DS_STATUS_NONE */

void DsMenuLayoutFor(float width, DsMenuLayout* out);
/* The button under (x, y), or -1. */
int DsMenuHit(const DsMenuLayout* l, float x, float y);
/* The DS_ACT_ bits a left click at (x, y) asks for (0 outside the buttons). */
uint32_t DsMenuClick(const DsMenuLayout* l, float x, float y);

/* One mailbox for the session: lock-free, bits are ORed in and taken all at once, so no pick is lost when two
 * arrive before the game thread looks. */
void DsMailboxPost(uint32_t act);
uint32_t DsMailboxTake(void);
void DsStatusSet(DsMenuStatus s);
DsMenuStatus DsStatusGet(void);
/* Whether the screen is drawn (its opened(1/0) callback, render thread), for the game thread's log. */
void DsShownSet(int shown);
int DsShownGet(void);

/* A stratagem code: 1 to 9 of U, D, L, R (HfStratagem.code). 1 valid, 0 not. */
int DsCodeValid(const char* code);

#endif
