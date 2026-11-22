/* auto_launch: decision, follow-up and log text. No HellForge calls here (see ds_launch.h). */
#include <stdio.h>
#include "ds_launch.h"

DsLaunchAction DsLaunchDecide(const DsLaunchInputs* in, const char** why)
{
    if (in->state != 3) { *why = "not on the ship"; return DS_LAUNCH_WAIT; }
    if (!in->code_ok) { *why = "game code differs from the reviewed bytes"; return DS_LAUNCH_REFUSE; }
    if (in->players != 1) { *why = in->players < 0 ? "player count not readable" : "not solo"; return DS_LAUNCH_REFUSE; }
    if (in->host != 1) { *why = in->host < 0 ? "host flag not readable" : "not the host"; return DS_LAUNCH_REFUSE; }
    if (in->ship_seconds < DS_LAUNCH_SETTLE) { *why = "ship settling"; return DS_LAUNCH_WAIT; }
    if (in->guard_ok != 1) { *why = in->guard_ok < 0 ? "peers not readable" : "StartTransition's guard would stop it"; return DS_LAUNCH_WAIT; }
    if (in->transition != 0 || in->requested == 3 || in->destination != 2) { *why = "a transition is already running"; return DS_LAUNCH_WAIT; }
    if (in->load_phase != 0) { *why = "the game is loading"; return DS_LAUNCH_WAIT; }
    if (in->presenter != 0) { *why = "a menu is open"; return DS_LAUNCH_WAIT; }
    if (!in->record_read || !in->count) { *why = "no mission in the galaxy list"; return DS_LAUNCH_REFUSE; }
    if (in->row >= DS_LAUNCH_ROWS || in->key_a == 0xFFFFFFFFu) { *why = "record 0 is not a mission"; return DS_LAUNCH_REFUSE; }
    *why = NULL;
    return DS_LAUNCH_GO;
}

static void Int(char* out, size_t size, int v)
{
    if (v < 0) snprintf(out, size, "?");
    else snprintf(out, size, "%d", v);
}

void DsLaunchInputsLine(const DsLaunchInputs* in, char* out, size_t size)
{
    char pl[8], ho[8], tr[8], rq[8], de[8], lo[8], me[8], rec[64];
    Int(pl, sizeof pl, in->players); Int(ho, sizeof ho, in->host); Int(tr, sizeof tr, in->transition);
    Int(rq, sizeof rq, in->requested); Int(de, sizeof de, in->destination); Int(lo, sizeof lo, in->load_phase);
    Int(me, sizeof me, in->presenter);
    if (in->record_read) snprintf(rec, sizeof rec, "record 0 keys 0x%x/0x%x row %u", in->key_a, in->key_b, in->row);
    else snprintf(rec, sizeof rec, "record 0 ?");
    snprintf(out, size, "LAUNCH inputs: state %u for %.0f s, players %s, host %s, guard %s, transition %s, requested %s, "
        "destination %s, load %s, menu %s, code %s, missions %u, %s, pick %s", in->state, in->ship_seconds, pl, ho,
        in->guard_ok < 0 ? "?" : in->guard_ok ? "ok" : "blocked", tr, rq, de, lo, me, in->code_ok ? "ok" : "DIFFERS",
        in->count, rec, in->pick_a == 0xFFFFFFFFu ? "none" : "set");
}

DsLaunchStage DsLaunchFollow(DsLaunchStage now, float since_call, uint32_t state, int requested, const char** why)
{
    *why = NULL;
    switch (now)
    {
    case DS_LS_CALLED:
        if (requested == 3 || state == 6) return DS_LS_MARKED;
        if (since_call > DS_LAUNCH_MARK_WAIT) { *why = "the launch mark (+0x166D8 = 3) never appeared"; return DS_LS_FAILED; }
        return now;
    case DS_LS_MARKED:
        if (state == 6) return DS_LS_PREPARING;
        if (state == 4) return DS_LS_MISSION;
        if (since_call > DS_LAUNCH_PREPARE_WAIT) { *why = "no Ship -> PrepareMission"; return DS_LS_FAILED; }
        return now;
    case DS_LS_PREPARING:
        if (state == 4) return DS_LS_MISSION;
        if (state != 6) { *why = "PrepareMission left for another state"; return DS_LS_FAILED; }
        if (since_call > DS_LAUNCH_PREPARE_WAIT + DS_LAUNCH_MISSION_WAIT) { *why = "no PrepareMission -> Mission"; return DS_LS_FAILED; }
        return now;
    default:
        return now;
    }
}
