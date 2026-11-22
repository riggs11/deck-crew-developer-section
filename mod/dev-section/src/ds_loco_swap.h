/* ds_loco_swap.h (Backend, 0.2.131): the locomotion-set swap's state machine, pure (no game, no clock of its own), so it
 * can be tested offline (tests/test_ds_loco.c). The game side is given as callbacks: resolve (the private / shared T
 * and the key), read (0 = ok), write (a plain memcpy on the heap address), log (one finished line) and posture (the
 * re-apply after a swap). Rules (lead + QA review of 0.2.131):
 *   - mission mode: SAVE once per visit (the ship copy, record 0 must be the bridge set), then COPY shared -> private,
 *     read back byte for byte, then the posture re-apply; pins: shared record 0 = stand, the ship copy record 0 =
 *     bridge. Not resolvable / pins not met yet: retried each tick for DS_LOCO_RETRY_MS, FAIL logged once after.
 *   - every write re-resolves first and writes only while the private T is still the saved address (N1).
 *   - WATCH (1 Hz while applied): record 0 rewritten by the game -> the shared set again (re-resolved first).
 *   - lobby: RESTORE (the ship copy back, read back, then the posture re-apply); leaving the ship: RESTORE leaving,
 *     only off state 4 (`leave_ok`, N3), else / when T no longer resolves: SKIPPED. The visit ends there.
 *   - unload: the ship copy back only while a COPY is active and T still resolves to the same address. */
#ifndef DS_LOCO_SWAP_H
#define DS_LOCO_SWAP_H

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define DS_LOCO_SIZE 0x1210u
#define DS_LOCO_BRIDGE 0x712947D6u
#define DS_LOCO_STAND 0xF2F926ABu
#define DS_LOCO_RETRY_MS 5000u
#define DS_LOCO_WATCH_MS 1000u

typedef struct DsLocoOps
{
    void* ctx;
    int (*resolve)(void* ctx, uintptr_t* priv, uintptr_t* shared, uint32_t* key, uint32_t* idx); /* 1 = the Helldiver's T found */
    int (*read)(void* ctx, uintptr_t at, void* out, size_t n);                                    /* 0 = ok */
    void (*write)(void* ctx, uintptr_t at, const void* src, size_t n);                             /* plain memcpy */
    void (*log)(void* ctx, const char* line);
    void (*posture)(void* ctx, uint32_t key, const char* after);
} DsLocoOps;

typedef struct DsLoco
{
    int saved, applied, failed, visit, watch_lines;
    uintptr_t T;
    uint64_t watch_at, retry_until;
    uint8_t ship[DS_LOCO_SIZE], buf[DS_LOCO_SIZE], src[DS_LOCO_SIZE];
} DsLoco;

enum { DS_LOCO_OFF, DS_LOCO_LOBBY, DS_LOCO_MISSION };

static inline void DsLocoLog(const DsLocoOps* o, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
static inline void DsLocoLog(const DsLocoOps* o, const char* fmt, ...)
{
    char line[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    o->log(o->ctx, line);
}

/* T := src, read back: the bytes that read back as written */
static inline uint32_t DsLocoWrite(DsLoco* s, const DsLocoOps* o, uintptr_t T, const uint8_t* src)
{
    o->write(o->ctx, T, src, DS_LOCO_SIZE);
    if (o->read(o->ctx, T, s->buf, DS_LOCO_SIZE)) return 0;
    uint32_t n = 0;
    for (uint32_t k = 0; k < DS_LOCO_SIZE; k++) n += s->buf[k] == src[k];
    return n;
}

static inline uint32_t DsLocoRec0(const DsLocoOps* o, uintptr_t at)
{
    uint32_t v = 0;
    return at && !o->read(o->ctx, at, &v, 4) ? v : 0;
}

/* the private T now, re-resolved; 1 when it is still the saved address */
static inline int DsLocoSame(DsLoco* s, const DsLocoOps* o, uintptr_t* shared, uint32_t* key, uintptr_t* now_t)
{
    uintptr_t priv = 0;
    uint32_t idx = 0;
    *now_t = 0;
    if (!o->resolve(o->ctx, &priv, shared, key, &idx)) return 0;
    *now_t = priv;
    return priv && priv == s->T;
}

/* The ship copy back (lobby / leaving / unload), re-resolved first. */
static inline void DsLocoRestore(DsLoco* s, const DsLocoOps* o, const char* what, int posture)
{
    uintptr_t shared = 0, now_t = 0;
    uint32_t key = 0;
    s->applied = 0;
    if (!s->saved) return;
    if (!DsLocoSame(s, o, &shared, &key, &now_t))
    {
        DsLocoLog(o, "%s: T %llx no longer resolves (now %llx): not written back -> SKIPPED", what, (unsigned long long)s->T, (unsigned long long)now_t);
        return;
    }
    uint32_t n = DsLocoWrite(s, o, s->T, s->ship), r0 = DsLocoRec0(o, s->T);
    DsLocoLog(o, "%s: T %llx := the ship copy, record 0 %08x, read back %u of %u bytes -> %s", what, (unsigned long long)s->T, r0, n, DS_LOCO_SIZE,
        n == DS_LOCO_SIZE && r0 == DS_LOCO_BRIDGE ? "OK" : "FAIL");
    if (posture && n == DS_LOCO_SIZE) o->posture(o->ctx, key, "RESTORE");
}

/* One tick. mode: DS_LOCO_*; enabled: cfg ship_loco; phase 0 = before the avatar switch (the mission side), 1 = after it
 * (the lobby / leaving side, the watch); leave_ok: the game state off the ship is not yet the mission (N3); state for the
 * log line. */
static inline void DsLocoStep(DsLoco* s, const DsLocoOps* o, int mode, int enabled, int phase, uint64_t now, int leave_ok, unsigned state)
{
    int want = mode == DS_LOCO_MISSION && enabled;
    if (phase == 0)
    {
        if (!want) { s->failed = 0; s->retry_until = 0; return; }
        if (s->applied || s->failed) return;
        if (!s->retry_until) s->retry_until = now + DS_LOCO_RETRY_MS;
        uintptr_t priv = 0, shared = 0;
        uint32_t key = 0, idx = 0;
        int got = o->resolve(o->ctx, &priv, &shared, &key, &idx);
        if (got && priv && s->saved && priv != s->T) s->saved = 0; /* the game built a new private copy: save it again */
        uint32_t s0 = DsLocoRec0(o, shared), p0 = DsLocoRec0(o, priv);
        int pins = got && priv && shared && s0 == DS_LOCO_STAND && (s->saved || p0 == DS_LOCO_BRIDGE);
        if (!pins)
        {
            if (now < s->retry_until) return; /* N2: not there yet: the next tick */
            s->failed = 1;
            DsLocoLog(o, "LOCO COPY: private T %llx (key %u, idx %d), shared %llx: pins %s after %u ms (shared record 0 %08x, want %08x; private %08x, want %08x) -> FAIL, nothing written",
                (unsigned long long)priv, key, (int)idx, (unsigned long long)shared, !got ? "the Helldiver not resolvable" : !priv ? "no private override"
                : !shared ? "no shared set" : "not met", DS_LOCO_RETRY_MS, s0, DS_LOCO_STAND, p0, DS_LOCO_BRIDGE);
            return;
        }
        if (!s->saved)
        {
            if (o->read(o->ctx, priv, s->ship, DS_LOCO_SIZE)) { s->failed = 1; DsLocoLog(o, "LOCO SAVE: the ship copy of T %llx not readable -> FAIL", (unsigned long long)priv); return; }
            s->saved = 1;
            s->T = priv;
            DsLocoLog(o, "LOCO SAVE (mission, visit %d): private T %llx (key %u, idx %d), 0x%X bytes, record 0 %08x -> saved", ++s->visit,
                (unsigned long long)priv, key, (int)idx, DS_LOCO_SIZE, p0);
        }
        if (o->read(o->ctx, shared, s->src, DS_LOCO_SIZE)) { s->failed = 1; DsLocoLog(o, "LOCO COPY: the shared set %llx not readable -> FAIL", (unsigned long long)shared); return; }
        uint32_t n = DsLocoWrite(s, o, priv, s->src), p1 = DsLocoRec0(o, priv);
        s->applied = 1;
        s->watch_at = now + DS_LOCO_WATCH_MS;
        DsLocoLog(o, "LOCO COPY: private T %llx (key %u, idx %d) := shared %llx, record 0 %08x -> %08x, read back %u of %u bytes -> %s", (unsigned long long)priv,
            key, (int)idx, (unsigned long long)shared, p0, p1, n, DS_LOCO_SIZE, n == DS_LOCO_SIZE && p1 == DS_LOCO_STAND ? "OK" : "FAIL");
        if (n == DS_LOCO_SIZE) o->posture(o->ctx, key, "COPY");
        return;
    }
    /* phase 1: the watch */
    if (s->applied && want)
    {
        if (now < s->watch_at) return;
        s->watch_at = now + DS_LOCO_WATCH_MS;
        uint32_t r0 = DsLocoRec0(o, s->T);
        if (r0 == DS_LOCO_STAND) return;
        uintptr_t shared = 0, now_t = 0;
        uint32_t key = 0;
        if (!DsLocoSame(s, o, &shared, &key, &now_t) || !shared || o->read(o->ctx, shared, s->src, DS_LOCO_SIZE))
        {
            if (s->watch_lines++ < 20) DsLocoLog(o, "LOCO WATCH re-apply: record 0 of T %llx is %08x but T now resolves to %llx: not written -> SKIPPED",
                (unsigned long long)s->T, r0, (unsigned long long)now_t);
            return;
        }
        uint32_t n = DsLocoWrite(s, o, s->T, s->src);
        if (s->watch_lines++ < 20) DsLocoLog(o, "LOCO WATCH re-apply: record 0 of T %llx rewritten to %08x by the game; shared set re-applied, read back %u of %u bytes -> %s",
            (unsigned long long)s->T, r0, n, DS_LOCO_SIZE, n == DS_LOCO_SIZE ? "OK" : "FAIL");
        return;
    }
    if (s->applied && !want)
    {
        if (mode == DS_LOCO_OFF)
        {
            char what[64];
            if (!leave_ok)
            {
                s->applied = 0;
                DsLocoLog(o, "LOCO RESTORE leaving (state %u): already the mission state: not written back -> SKIPPED", state);
            }
            else
            {
                snprintf(what, sizeof what, "LOCO RESTORE leaving (state %u)", state);
                DsLocoRestore(s, o, what, 0);
            }
            s->saved = 0; /* the visit ends */
        }
        else DsLocoRestore(s, o, "LOCO RESTORE", 1);
        return;
    }
    if (mode == DS_LOCO_OFF && !s->applied) s->saved = 0;
}

/* The mod taken out: the ship copy back only while a COPY is active and T still resolves to the same address. */
static inline void DsLocoUnload(DsLoco* s, const DsLocoOps* o)
{
    if (!s->applied || !s->saved) { DsLocoLog(o, "LOCO RESTORE unload: no COPY active -> nothing to do"); return; }
    DsLocoRestore(s, o, "LOCO RESTORE unload", 0);
}

#endif
