/* ds_loggate.h (0.3.0rl1, the release build; Riggs: the public open-source 0.3.0; the lead: "one summary line per system at hub
 * build; no periodic or debug spam"): the release log gate. Every line the mod logs through HF_API(mod)->log passes here first
 * (main.c routes HF_API through its own copy of the host's table; cfg log_verbose = 1 lets every line through, as before 0.3.0).
 * A window opens at each hub build and each game state change (DsLogGateReset). Per system (the line's first word, or
 * "DSLUA <word>" for the companion's) and per window:
 *   - in its first DS_LG_WINDOW_MS: the first line passes (each system says it is there), then only verdict lines ("-> OK" ...),
 *     up to DS_LG_PER_TAG in all; after that none (no periodic line ever);
 *   - 0.3.0rl1b (Main's spec; the Tester / Bug-test B2): a FAIL / REFUSED / WARN line ALWAYS passes, at any time, never capped.
 *     Only an EXACT repeat of one (the same text) is held: its first time passes, then DS_LG_REPEAT at most once a minute ("this
 *     line repeated N x in the last minute"), the other repeats counted in rep_held;
 *   - CMD lines (a dev command's answer: dev_commands is off in the release) and the release / job / settings lines always pass;
 *   - everything else (detail, per-unit, periodic) is held back and counted.
 * Pure C, no game call: tests/test_loggate.c replays a real session log through it. */
#pragma once
#include <stdint.h>
#include <string.h>

#define DS_LG_TAGS 256
#define DS_LG_PER_TAG 3
#define DS_LG_WINDOW_MS 60000ull
#define DS_LG_REPEATS 64            /* the exact FAIL / WARN lines remembered (the oldest replaced) */
#define DS_LG_REPEAT_MS 60000ull    /* a repeat's note at most once a minute */
#define DS_LG_REPEAT 3              /* DsLogPass: hold this line, log "repeated rep_n x" for it instead */

typedef struct DsLogGate
{
    uint32_t tag[DS_LG_TAGS];
    int n[DS_LG_TAGS];
    uint64_t rep[DS_LG_REPEATS];             /* an exact FAIL / WARN line's hash */
    int rep_count[DS_LG_REPEATS];            /* its repeats held since its last note */
    unsigned long long rep_at[DS_LG_REPEATS]; /* when it was last let through or noted */
    int rep_next, rep_n;                     /* the slot to replace next; DS_LG_REPEAT's count */
    long passed, held, rep_held, visits;
    unsigned long long t0;
} DsLogGate;

static uint32_t DsLgHash(const char* s, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
    return h ? h : 1;
}

static uint64_t DsLgHash64(const char* s)
{
    uint64_t h = 1469598103934665603ull;
    for (; *s; s++) h = (h ^ (uint8_t)*s) * 1099511628211ull;
    return h ? h : 1;
}

/* the system: the first word (up to a blank or ':'), the companion's "DSLUA" with its next word */
static uint32_t DsLgTag(const char* t)
{
    size_t a = strcspn(t, " :");
    if (a == 5 && !strncmp(t, "DSLUA", 5) && t[a] == ' ')
    {
        size_t b = a + 1 + strcspn(t + a + 1, " :");
        return DsLgHash(t, b);
    }
    return DsLgHash(t, a);
}

static int DsLgAlways(const char* t)
{
    static const char* const w[] = {"CMD ", "JOBS ", "RELEASE ", "Developer Section ", "init done", "DSLUA JOBS ", "DEVCMD "};
    for (unsigned i = 0; i < sizeof w / sizeof w[0]; i++) if (!strncmp(t, w[i], strlen(w[i]))) return 1;
    return 0;
}

static int DsLgFail(const char* t) { return strstr(t, "FAIL") != NULL || strstr(t, "REFUSED") != NULL || strstr(t, "WARN") != NULL; }
static int DsLgSummary(const char* t) { return strstr(t, "-> ") != NULL; }

static void DsLogGateReset(DsLogGate* g, unsigned long long now_ms)
{
    g->t0 = now_ms;
    memset(g->tag, 0, sizeof g->tag);
    memset(g->n, 0, sizeof g->n);
    g->visits++;
}

/* 1: log this line; DS_LG_REPEAT: hold it, log its "repeated g->rep_n x" note; 0: hold it (now_ms: a millisecond clock) */
static int DsLogPass(DsLogGate* g, const char* t, unsigned long long now_ms)
{
    if (DsLgAlways(t)) { g->passed++; return 1; }
    if (DsLgFail(t)) /* always, but an exact repeat at most once a minute */
    {
        uint64_t h = DsLgHash64(t);
        for (int k = 0; k < DS_LG_REPEATS; k++)
            if (g->rep[k] == h)
            {
                g->rep_count[k]++;
                if (now_ms - g->rep_at[k] >= DS_LG_REPEAT_MS) { g->rep_n = g->rep_count[k]; g->rep_count[k] = 0; g->rep_at[k] = now_ms; g->held++; return DS_LG_REPEAT; }
                g->held++;
                g->rep_held++;
                return 0;
            }
        int k = g->rep_next;
        g->rep_next = (k + 1) % DS_LG_REPEATS;
        g->rep[k] = h;
        g->rep_count[k] = 0;
        g->rep_at[k] = now_ms;
        g->passed++;
        return 1;
    }
    uint32_t h = DsLgTag(t);
    unsigned i = h % DS_LG_TAGS;
    for (unsigned k = 0; k < DS_LG_TAGS && g->tag[i] && g->tag[i] != h; k++) i = (i + 1) % DS_LG_TAGS;
    if (!g->tag[i]) g->tag[i] = h; /* a new system this visit (a full table: shares the last slot, still capped) */
    int open = now_ms - g->t0 < DS_LG_WINDOW_MS, first = g->n[i] == 0;
    int pass = open && g->n[i] < DS_LG_PER_TAG && (first || DsLgSummary(t));
    if (pass) { g->n[i]++; g->passed++; }
    else g->held++;
    return pass;
}
