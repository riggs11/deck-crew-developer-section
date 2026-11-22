#include <stdatomic.h>
#include <string.h>
#include "ds_menu.h"

const char* const kDsMenuTitle = "DEV TERMINAL";
const char* const kDsMenuHint = "Esc closes";

static const char* const kLabels[DS_BUTTON_COUNT] = {"FULL HEAL", "CLOSE"};

const char* DsButtonLabel(DsButton b) { return (unsigned)b < DS_BUTTON_COUNT ? kLabels[b] : "?"; }

const char* DsStatusText(DsMenuStatus s)
{
    switch (s)
    {
    case DS_STATUS_HEALED: return "Healed: health full, limbs mended";
    case DS_STATUS_HEAL_FAILED: return "Heal refused (see the mod's log)";
    default: return NULL;
    }
}

/* Panel 640 x 360 units, centred; header 64 high; two buttons side by side. */
void DsMenuLayoutFor(float width, DsMenuLayout* out)
{
    const float pw = 640, ph = 360, hh = 64, pad = 32, bh = 72, gap = 24;
    float x0 = (width - pw) / 2, y0 = (1080 - ph) / 2;
    memset(out, 0, sizeof *out);
    out->panel = (DsBox){x0, y0, x0 + pw, y0 + ph};
    out->header = (DsBox){x0, y0, x0 + pw, y0 + hh};
    out->title_x = x0 + pad;
    out->title_y = y0 + hh / 2;
    float by = y0 + hh + pad + 24, bw = (pw - 2 * pad - gap) / 2;
    out->button[DS_BUTTON_HEAL] = (DsBox){x0 + pad, by, x0 + pad + bw, by + bh};
    out->button[DS_BUTTON_CLOSE] = (DsBox){x0 + pad + bw + gap, by, x0 + pw - pad, by + bh};
    out->status_x = x0 + pad;
    out->status_y = by + bh + 48;
    out->hint_x = x0 + pw - pad;
    out->hint_y = y0 + ph - 28;
}

int DsMenuHit(const DsMenuLayout* l, float x, float y)
{
    for (int i = 0; i < DS_BUTTON_COUNT; i++)
    {
        const DsBox* b = &l->button[i];
        if (x >= b->x0 && x < b->x1 && y >= b->y0 && y < b->y1) return i;
    }
    return -1;
}

uint32_t DsMenuClick(const DsMenuLayout* l, float x, float y)
{
    switch (DsMenuHit(l, x, y))
    {
    case DS_BUTTON_HEAL: return DS_ACT_HEAL;
    case DS_BUTTON_CLOSE: return DS_ACT_CLOSE;
    default: return 0;
    }
}

static atomic_uint g_mailbox;
static atomic_int g_status;

void DsMailboxPost(uint32_t act) { if (act) atomic_fetch_or(&g_mailbox, act); }
uint32_t DsMailboxTake(void) { return atomic_exchange(&g_mailbox, 0u); }
void DsStatusSet(DsMenuStatus s) { atomic_store(&g_status, (int)s); }
DsMenuStatus DsStatusGet(void) { return (DsMenuStatus)atomic_load(&g_status); }

static atomic_int g_shown;

void DsShownSet(int shown) { atomic_store(&g_shown, shown ? 1 : 0); }
int DsShownGet(void) { return atomic_load(&g_shown); }

int DsCodeValid(const char* code)
{
    size_t n = code ? strlen(code) : 0;
    if (n < 1 || n > 9) return 0;
    for (size_t i = 0; i < n; i++)
        if (!strchr("UDLR", code[i])) return 0;
    return 1;
}
