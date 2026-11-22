#include "ds_pads.h"

const DsPad kDsPads[DS_PAD_COUNT] = {
    {"ARMORY", 5, -3.985f, -7.970f},
    {"STRATAGEMS", 0, -9.963f, -7.970f}, /* 0 = our stratagem picker (14 is the hellpod pre-drop loadout) */
    {"WAR TABLE", 15, -15.941f, -7.970f},
    /* 0.2.56 (Riggs: "why not make a hellpod up here?"): the hellpod's loadout, behind the WAR TABLE pad (the same
     * section's last two tile rows; not painted yet) */
    {"HELLPOD", DS_PAD_HELLPOD, -15.941f, -13.948f}};

int DsPadInside(const DsPad* pad, float x, float y)
{
    float dx = x - pad->cx, dy = y - pad->cy;
    return dx >= -DS_PAD_HALF && dx <= DS_PAD_HALF && dy >= -DS_PAD_HALF && dy <= DS_PAD_HALF;
}

void DsPadReset(DsPadState* s)
{
    s->inside = s->outside = 0;
    s->armed = 1;
}

DsPadEvent DsPadStep(DsPadState* s, int inside, float dt, int menu_open)
{
    if (dt < 0) dt = 0;
    if (!inside)
    {
        s->inside = 0;
        if (!s->armed && (s->outside += dt) >= DS_PAD_REARM) s->armed = 1;
        return DS_PAD_NONE;
    }
    s->outside = 0;
    if (!s->armed || menu_open) { s->inside = 0; return DS_PAD_NONE; }
    if ((s->inside += dt) < DS_PAD_DWELL) return DS_PAD_NONE;
    s->armed = 0;
    s->inside = 0;
    return DS_PAD_OPEN;
}

int32_t DsPadTop(const uint32_t* stack, uint32_t count, uint32_t max)
{
    if (!stack || !count || count > max) return -1;
    return (int32_t)stack[count - 1];
}
