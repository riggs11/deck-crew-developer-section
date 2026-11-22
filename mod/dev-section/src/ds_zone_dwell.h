/* ds_zone_dwell.h (Backend, 0.2.125): the lobby / mission switch's dwell as a pure state machine (no game, no clock of
 * its own), so it can be tested offline. A change of side is committed only once the new side has held `ms`; a flip back
 * within that is a cancel; a commit clears the pending state (0.2.124 bug: a cancel was logged 11 ms after a commit,
 * because the commit left the candidate set). */
#ifndef DS_ZONE_DWELL_H
#define DS_ZONE_DWELL_H

#include <stdint.h>

typedef struct DsDwell { int cand; uint64_t since; int held; } DsDwell;

enum { DS_DWELL_NONE, DS_DWELL_HELD, DS_DWELL_WAIT, DS_DWELL_COMMIT, DS_DWELL_CANCEL };

/* One tick: `committed` the side in effect, `raw` the side the position says now (both non-zero), `now` ms. Returns what
 * happened; *out = the side to use this tick. HELD = the first tick a change is held back, WAIT = still held back,
 * COMMIT = the change takes effect now (*held_ms = how long the new side held), CANCEL = back on the committed side
 * before the dwell ran out. */
static inline int DsDwellStep(DsDwell* d, int committed, int raw, uint64_t now, uint32_t ms, int* out, uint64_t* held_ms)
{
    *out = committed;
    *held_ms = 0;
    if (raw == committed)
    {
        int was = d->cand != 0;
        d->cand = d->held = 0;
        return was ? DS_DWELL_CANCEL : DS_DWELL_NONE;
    }
    if (d->cand != raw) { d->cand = raw; d->since = now; d->held = 0; }
    if (now - d->since < ms)
    {
        return d->held++ ? DS_DWELL_WAIT : DS_DWELL_HELD;
    }
    *held_ms = now - d->since;
    *out = raw;
    d->cand = d->held = 0; /* committed: nothing pending any more */
    return DS_DWELL_COMMIT;
}

#endif
