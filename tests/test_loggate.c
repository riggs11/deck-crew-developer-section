/* test_loggate.c (0.3.0rl1): the release log gate (tools/ds_loggate.h) over Main's real rg0 run (inputs/rg0-run-247078f3.log,
 * 1,652 lines in 74 s, the hub built at +32 s), stretched to 5 minutes on the hub: the stretch after the build (+10 s .. the end)
 * repeated, so every periodic source keeps firing as it did. Checks:
 *   - before 0.3.0 (no gate): the lines in the 5 minutes (for the record);
 *   - with the gate: every system at most DS_LG_PER_TAG lines a visit; the build's first line of each system kept; every verdict /
 *     FAIL line of the build kept up to the cap; after the build's first minute NO periodic line passes (0 lines in minutes 2-5);
 *   - the JOBS / CMD / release lines always pass; a second hub build resets the budgets (each system speaks again, once more).
 * Build: zig cc -std=c11 -Itools tests/test_loggate.c; run: test_loggate.exe inputs/rg0-run-247078f3.log */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ds_loggate.h"

typedef struct { double t; char* s; } Line;
static Line L[4000];
static int nl;
static int fails, n;
static void check(int ok, const char* what) { n++; if (!ok) { fails++; printf("FAIL %s\n", what); } else printf("ok   %s\n", what); }

static double Sec(const char* s) { int h = 0, m = 0; double x = 0; sscanf(s, "%d:%d:%lf", &h, &m, &x); return h * 3600 + m * 60 + x; }

int main(int argc, char** argv)
{
    FILE* f = fopen(argc > 1 ? argv[1] : "inputs/rg0-run-247078f3.log", "rb");
    if (!f) { printf("FAIL no log\n"); return 1; }
    char buf[8192];
    double t0 = -1;
    while (fgets(buf, sizeof buf, f) && nl < 4000)
    {
        buf[strcspn(buf, "\r\n")] = 0;
        char* sp = strchr(buf, ' ');
        if (!sp) continue;
        *sp = 0;
        double t = Sec(buf);
        if (t0 < 0) t0 = t;
        L[nl].t = t - t0;
        L[nl++].s = strdup(sp + 1);
    }
    fclose(f);
    int hub = -1;
    for (int i = 0; i < nl; i++) if (!strncmp(L[i].s, "JOBS (", 6)) { hub = i; break; }
    check(nl > 1500 && hub > 0, "the real run read (1,652 lines), its hub build found (the first JOBS line)");
    double th = L[hub].t, tend = L[nl - 1].t;
    /* the replay: the run as it was, then [th + 10, tend] repeated to th + 300 */
    DsLogGate g;
    memset(&g, 0, sizeof g);
    long raw5 = 0, pass5 = 0, pass_late = 0, raw_late = 0, pass_build = 0;
    int per[DS_LG_TAGS] = {0}, worst = 0;
    char late_ex[3][200] = {"", "", ""};
    int nex = 0;
    double span = tend - (th + 10);
    for (int rep = 0;; rep++)
    {
        double shift = rep ? (th + 10 - L[0].t) + rep * span - (th + 10) + (th + 10) : 0;
        int done = 0;
        for (int i = 0; i < nl; i++)
        {
            double t;
            if (rep == 0) t = L[i].t;
            else { if (L[i].t < th + 10) continue; t = L[i].t + rep * span; }
            if (t > th + 300) { done = 1; break; }
            if (rep == 0 && !strncmp(L[i].s, "devsec: state ", 14)) DsLogGateReset(&g, (unsigned long long)(t * 1000)); /* a state change (main.c: its listener) */
            if (i == hub && rep == 0) DsLogGateReset(&g, (unsigned long long)(t * 1000)); /* the hub build (main.c: beside JobsLine) */
            int in5 = t >= th;
            raw5 += in5;
            raw_late += t >= th + 60;
            int p = DsLogPass(&g, L[i].s, (unsigned long long)(t * 1000));
            if (p && in5) pass5++;
            if (p && t < th + 60 && t >= th) pass_build++;
            if (p == 1 && t >= th + 60 && !DsLgFail(L[i].s)) { pass_late++; if (nex < 3) snprintf(late_ex[nex++], sizeof late_ex[0], "%.0f s: %.150s", t - th, L[i].s); }
        }
        (void)shift;
        if (done) break;
    }
    for (int k = 0; k < DS_LG_TAGS; k++) { per[k] = g.n[k]; if (per[k] > worst) worst = per[k]; }
    printf("     before 0.3.0: %ld lines in the 5 minutes on the hub (%ld after its first minute); with the gate: %ld (%ld in the build's minute, %ld after)\n",
        raw5, raw_late, pass5, pass_build, pass_late);
    for (int i = 0; i < nex; i++) printf("     after the first minute: %s\n", late_ex[i]);
    check(worst <= DS_LG_PER_TAG, "every system at most 3 non-FAIL lines this visit (the always-lines aside)");
    check(pass_late == 0, "no periodic line after the build's first minute (minutes 2-5: 0 lines but FAIL / WARN lines)");
    printf("     exact FAIL / WARN repeats held over the 5 minutes: %ld (each distinct line passes; a repeat noted at most once a minute)\n", g.rep_held);
    /* rl1b (Main's spec): every DISTINCT FAIL / WARN line of the 5 minutes passed */
    {
        DsLogGate h;
        memset(&h, 0, sizeof h);
        DsLogGateReset(&h, 0);
        int distinct = 0, kept = 0;
        for (int i = 0; i < nl; i++)
        {
            int p = DsLogPass(&h, L[i].s, (unsigned long long)(L[i].t * 1000));
            if (!DsLgFail(L[i].s) || DsLgAlways(L[i].s)) continue;
            int seen = 0;
            for (int j = 0; j < i && !seen; j++) seen = !strcmp(L[j].s, L[i].s);
            if (!seen) { distinct++; kept += p == 1; }
        }
        printf("     distinct FAIL / WARN lines in the run: %d, passed %d\n", distinct, kept);
        check(distinct > 10 && kept == distinct, "rl1b: every distinct FAIL / WARN line passes (none capped, none hidden)");
    }
    check(pass5 < raw5 / 5, "the 5 minutes: under a fifth of the lines");
    /* each system of the build kept its first line */
    {
        DsLogGate h;
        memset(&h, 0, sizeof h);
        DsLogGateReset(&h, 0);
        int sys = 0, kept = 0;
        for (int i = hub; i < nl; i++)
        {
            uint32_t tg = DsLgTag(L[i].s);
            int seen = 0;
            for (int j = hub; j < i && !seen; j++) seen = DsLgTag(L[j].s) == tg;
            int p = DsLogPass(&h, L[i].s, (unsigned long long)((L[i].t - th) * 1000));
            if (!seen && !DsLgAlways(L[i].s)) { sys++; kept += p; }
        }
        printf("     %d systems speak after the hub build; each one's first line kept: %d\n", sys, kept);
        check(sys > 20 && kept == sys, "every system's first line after the build kept");
    }
    /* the verdicts of the build */
    {
        DsLogGate h;
        memset(&h, 0, sizeof h);
        DsLogGateReset(&h, 0);
        int rg0 = 0, rg0p = 0, jobs = 0, jobsp = 0;
        for (int i = hub; i < nl; i++)
        {
            int p = DsLogPass(&h, L[i].s, (unsigned long long)((L[i].t - th) * 1000));
            if (!strncmp(L[i].s, "RG0 ", 4) && strstr(L[i].s, "-> ")) { rg0++; rg0p += p; }
            if (!strncmp(L[i].s, "JOBS ", 5)) { jobs++; jobsp += p; }
        }
        check(jobs >= 2 && jobsp == jobs, "the JOBS lines all kept");
        printf("     RG0 verdict lines: %d, kept %d (the cap is 3 a system)\n", rg0, rg0p);
        check(rg0p == (rg0 < 3 ? rg0 : 3), "the RG0 verdicts kept up to the cap");
    }
    {
        DsLogGate h;
        memset(&h, 0, sizeof h);
        check(DsLogPass(&h, "CMD t jobs", 0) && DsLogPass(&h, "CMD t jobs", 0) && DsLogPass(&h, "CMD t jobs", 0) && DsLogPass(&h, "CMD t jobs", 0), "CMD lines always pass");
        check(DsLogPass(&h, "WIND on: x", 0) && !DsLogPass(&h, "WIND detail", 0) && DsLogPass(&h, "WIND check -> OK", 0) && DsLogPass(&h, "WIND x FAIL y", 0) && DsLogPass(&h, "WIND z -> OK", 0) && !DsLogPass(&h, "WIND w -> OK", 0),
            "a system: its first line, then verdicts, 3 in all; a FAIL apart (never counted in the 3)");
        int all = 1;
        char line[64];
        for (int k = 0; k < 40; k++) { snprintf(line, sizeof line, "WIND row %d FAIL", k); all &= DsLogPass(&h, line, 1000) == 1; }
        check(all, "rl1b: 40 distinct FAIL lines of one system: all pass (no budget)");
        check(DsLogPass(&h, "WIND w WARN x", 1000) == 1 && DsLogPass(&h, "WIND w WARN x", 2000) == 0 && DsLogPass(&h, "WIND w WARN x", 30000) == 0, "rl1b: an exact WARN repeat is held within the minute");
        check(DsLogPass(&h, "WIND w WARN x", 61500) == DS_LG_REPEAT && h.rep_n == 3 && h.rep_held == 2, "rl1b: a minute on, the repeat's note (3 x) instead; the 2 before it counted");
        check(DsLogPass(&h, "CREW x -> FAIL (still)", 120000) == 1, "a FAIL passes after the window's first minute too");
        check(DsLogPass(&h, "CREW y -> OK", 120000) == 0, "... a verdict does not (no periodic line)");
        DsLogGateReset(&h, 0);
        check(DsLogPass(&h, "WIND again: x", 0), "the next hub build: the budgets reset");
        check(DsLgTag("DSLUA WIND on") != DsLgTag("DSLUA EXPOSURE x") && DsLgTag("DSLUA WIND on") == DsLgTag("DSLUA WIND: y"), "the companion's lines: one system per word after DSLUA");
    }
    printf("test_loggate: %d of %d ok\n", n - fails, n);
    return fails ? 1 : 0;
}
