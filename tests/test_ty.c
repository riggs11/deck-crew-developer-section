/* test_ty.c (0.3.0rl1b): the thank-you corner, the real block of work/src/main.c (tests/extract_ty.py cuts it into ty.inc.c), on stubs:
 *   - nothing before the hub props; the pillars' package asked once (behind the memory gate); the units wait for their kinds;
 *   - all 18 units placed at their poses (the Designer's z 0 = HR.ground; the murals / plinth / flag ours, the 10 pillars the game's
 *     by id), the 8 boxes at the walk-surface frame; read back OK; the community wall's plaques gone from the table;
 *   - the flag handed to KEEPMOVE (TyKeep -> KmAdd), the loop seen running (listed, node 1 changed) -> OK; a still flag -> FAIL;
 *   - a kind never in the engine: placed without it after 60 s, named, FAIL.
 * Build: python tests/extract_ty.py work/src/main.c T/ty.inc.c; zig cc -std=c11 -I T -I work/src tests/test_ty.c */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ds_floor2k.h"
#include "ds_floor_probe.h"
#include "ds_hub_walls.h"
#include "ds_thankyou.h"
typedef struct HfMod HfMod;
typedef struct { int (*read)(uintptr_t, void*, size_t); void (*log)(HfMod*, const char*, ...); uintptr_t (*module_base)(const char*, size_t*); int (*code_matches)(uintptr_t, const char*); } HfApi;
static uintptr_t BaseS(const char* m, size_t* n);
static int MatchS(uintptr_t a, const char* pat);
static int RdS(uintptr_t a, void* o, size_t n) { memcpy(o, (const void*)a, n); return 0; }
static char last[900], all[40000];
static void LogS(HfMod* m, const char* f, ...) { (void)m; va_list ap; va_start(ap, f); vsnprintf(last, sizeof last, f, ap); va_end(ap); printf("  %s\n", last); strncat(all, last, sizeof all - strlen(all) - 2); strcat(all, "\n"); }
static const HfApi kApi = {RdS, LogS, BaseS, MatchS};
#define HF_API(m) (&kApi)
#define F2K_UNIT_TYPE 0xE0A48D0BE9A7453Full
#define PLAT_COLLIDER 0x94C86965717BEC79ull
enum { PLAT_IDLE, PLAT_DONE };
static struct { float m[16]; int phase; } P = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 100, 200, 600, 1}, PLAT_DONE};
static struct { int tried; float ground, surface; } HR = {1, 599.99f, 600.02f};
static struct { uint32_t pad[2]; uint32_t h; uint32_t pad2; } g_obj[64];
static float g_pose[64][16];
static uint64_t g_res[64];
static int g_alive[64], g_nu = 1, g_missing_kind = -1, g_asked, g_gate = 1, g_kmadd, g_still, g_flag_unit;
static void* g_world = (void*)0x1000;
static void* FpWorld(HfMod* m) { (void)m; return g_world; }
typedef void* (*HfFn_WorldSpawnUnit)(void*, uint64_t*, const uint64_t*, const float*, int, int, int, int);
static void* SpawnS(void* w, uint64_t* res, const uint64_t* name, const float* pose, int a, int b, int c, int d)
{
    (void)w; (void)name; (void)a; (void)b; (void)c; (void)d;
    int k = g_nu++;
    g_obj[k].h = (uint32_t)k; g_res[k] = *res; memcpy(g_pose[k], pose, sizeof g_pose[k]); g_alive[k] = 1;
    return &g_obj[k];
}
static HfFn_WorldSpawnUnit hf_fn_WorldSpawnUnit(HfMod* m) { (void)m; return SpawnS; }
static int FpNode0(HfMod* m, uint32_t h, float q[3]) { (void)m; if (!g_alive[h]) return 0; memcpy(q, g_pose[h] + 12, 12); return 1; }
static int PpCanGet(HfMod* m, uint64_t t, uint64_t n) { (void)m; return t == F2K_UNIT_TYPE && !(g_missing_kind >= 0 && n == kDsTyUnits[g_missing_kind].unit); }
__attribute__((unused)) static void PpRequest(HfMod* m, uint64_t id, const char* n) { (void)m; (void)id; (void)n; g_asked++; } /* rl1f: any package asked counts (none may be) */
__attribute__((unused)) static int LgMemOk(HfMod* m, const char** why, uint64_t* c, uint64_t* a) { (void)m; *why = "test refusal"; *c = *a = 0; return g_gate; }
static void KmAdd(HfMod* m, uint32_t unit, uint64_t res, const char* what) { (void)m; (void)res; (void)what; g_kmadd++; g_flag_unit = (int)unit; }
static int g_frame;
static int g_nodes = 12, g_past; /* rl1h: the flag unit's node count; reads at or past it counted */
typedef uint32_t (*HfFn_UnitNumSceneGraphItems)(uint32_t unit);
static uint32_t NumS(uint32_t u) { (void)u; return (uint32_t)g_nodes; }
static int g_sdk = 1, g_pin = 1, g_pin_calls; /* rl1i: the SDK name resolves / the pinned exe's bytes match */
static HfFn_UnitNumSceneGraphItems hf_fn_UnitNumSceneGraphItems(HfMod* m) { (void)m; return g_sdk ? NumS : NULL; }
static uint32_t PinS(uint32_t u) { g_pin_calls++; return NumS(u); }
static uintptr_t BaseS(const char* m, size_t* n) { (void)m; (void)n; return (uintptr_t)(void*)&PinS - 0x2047B0u; } /* exe + 0x2047B0 = PinS */
static int MatchS(uintptr_t a, const char* pat) { return g_pin && a == (uintptr_t)(void*)&PinS && !strcmp(pat, "48 83 EC 28 E8 07 91 E9 FF 48 8B C8 48 8B 10 FF 92 E8 00 00 00 8B 40 10 48 83 C4 28 C3"); }
static int CuPose(HfMod* m, uint32_t unit, int node, float out[16]) { if (node >= g_nodes) g_past++; (void)m; (void)node; memcpy(out, g_pose[unit], 64); if (!g_still) out[12] += 0.01f * (float)g_frame; return 1; }
static int CuDiffers(const float* a, const float* b) { for (int i = 0; i < 16; i++) if (fabsf(a[i] - b[i]) > 1e-4f) return 1; return 0; }
static int CuListed(HfMod* m, uint32_t unit) { (void)m; return g_kmadd && (int)unit == g_flag_unit ? 5 : -1; }
static struct { int ty_corner, ty_pillars, ty_flag, ty_flag_sm; } g_settings = {1, 1, 1, 1}; /* rl1d: the cfg kill switches */
#include "ty.inc.c"

static int fails, n;
static void check(int ok, const char* what) { n++; if (!ok) { fails++; printf("FAIL %s\n", what); } else printf("ok   %s\n", what); }
static void Run(int ticks) { for (int i = 0; i < ticks; i++) { g_frame++; TyTick(NULL, 0.1f); if (i % 20 == 0) TyKeep(NULL); } }
static void Reset(void) { TyLeave(); memset(g_alive, 0, sizeof g_alive); g_nu = 1; g_asked = 0; g_kmadd = 0; all[0] = 0; }

int main(void)
{
    check(DS_TY_UNITS == 18 && DS_TY_BOXES == 8, "the data: 18 units (6 murals, the plinth, 10 pillars, the flag), 8 boxes");
    HR.tried = 0;
    Run(50);
    check(g_nu == 1 && g_asked == 0, "nothing before the hub props");
    HR.tried = 1;
    Run(60);
    check(g_asked == 0 && g_nu - 1 == DS_TY_UNITS + DS_TY_BOXES, "rl1f: no package asked; 18 units + 8 boxes placed");
    int at = 0, ids = 0;
    for (int i = 0; i < DS_TY_UNITS; i++)
    {
        const float* m = g_pose[TY.unit[i]];
        float a = kDsTyUnits[i].yaw * 3.14159265f / 180.0f;
        at += fabsf(m[12] - (100 + kDsTyUnits[i].x)) < 1e-3f && fabsf(m[13] - (200 + kDsTyUnits[i].y)) < 1e-3f && fabsf(m[14] - (HR.ground + kDsTyUnits[i].z)) < 1e-3f
            && fabsf(m[0] - cosf(a)) < 1e-4f && fabsf(m[1] - sinf(a)) < 1e-4f;
        ids += g_res[TY.unit[i]] == kDsTyUnits[i].unit;
    }
    check(at == DS_TY_UNITS && ids == DS_TY_UNITS, "every unit at its pose (z on HR.ground, turned by its yaw) with its own id");
    check(strstr(all, "THANKYOU corner: 18 of 18 units placed (6 murals, the plinth, 10 of 10 game pillars, the flag), 18 read back where asked; 8 of 8 collision boxes, 8 read back; "
                      "the community wall's 3 plaques gone (not in the table) -> OK") != NULL, "the corner's read-back -> OK, the plaques gone");
    Run(60);
    check(g_kmadd > 0 && g_flag_unit == (int)TY.unit[DS_TY_UNITS - 1] && strstr(all, "in the world's moving list (+0x38); 12 scene graph nodes (the SDK name UnitNumSceneGraphItems); nodes 1..11: 11 read, 11 moved over 0.5 s (the first: node 1) -> OK (its 12 s loop running)"),
          "the flag handed to KEEPMOVE; its loop read back running -> OK");
    /* a still flag */
    Reset();
    g_still = 1;
    Run(120);
    check(strstr(all, "-> FAIL (the loop not seen running)") != NULL, "a still flag: FAIL");
    g_still = 0;
    /* a kind never in the engine */
    Reset();
    g_missing_kind = 2; /* the hellforge mural */
    Run(700);
    check(strstr(all, "not in the engine after 60 s -> not placed (FAIL)") && strstr(all, "17 of 18 units placed") && strstr(all, "-> FAIL"), "a kind never in: placed without it after 60 s, named, FAIL");
    g_missing_kind = -1;
    /* rl1f: the pillars are our unit copy; no package is ever asked */
    {
        int copies = 0, game = 0;
        for (int i = 0; i < DS_TY_UNITS; i++) { copies += kDsTyUnits[i].kind == 1 && kDsTyUnits[i].unit == 0xC3AAA00660D1E695ull; game += kDsTyUnits[i].unit == 0xEE5CC7B576605C7Full; }
        check(copies == 10 && game == 0 && g_asked == 0, "rl1f: the 10 pillars are the copy c3aaa00660d1e695, the game id gone; no package asked (pillars on)");
    }
    /* rl1d / rl1f: cfg ty_pillars 0 (the shipped default): no pillar, our 8 units, the 5 name murals 1.0 m lower, the Arrowhead not */
    Reset();
    g_settings.ty_pillars = 0;
    Run(60);
    int pil = 0, low = 0, arrow = 0, boxlow = 0;
    for (int i = 1; i < g_nu; i++) pil += g_alive[i] && g_res[i] == 0xC3AAA00660D1E695ull;
    for (int i = 0; i < DS_TY_UNITS; i++)
    {
        if (!TY.unit[i]) continue;
        float z = g_pose[TY.unit[i]][14] - HR.ground;
        if (!strncmp(kDsTyUnits[i].name, "mural ", 6) && strcmp(kDsTyUnits[i].name, "mural arrowhead")) low += fabsf(z - (kDsTyUnits[i].z - 1.0f)) < 1e-3f;
        if (!strcmp(kDsTyUnits[i].name, "mural arrowhead") || !strcmp(kDsTyUnits[i].name, "plinth")) arrow += fabsf(z - kDsTyUnits[i].z) < 1e-3f;
    }
    for (int b = 0; b < DS_TY_BOXES; b++)
        if (TY.box[b] && !strncmp(kDsTyBoxNames[b], "mural ", 6) && strcmp(kDsTyBoxNames[b], "mural arrowhead")) boxlow += fabsf(g_pose[TY.box[b]][14] - (HR.surface + kDsTyBoxes[b].cz - 1.0f)) < 1e-3f;
    check(g_asked == 0 && pil == 0 && strstr(all, "no pillars (cfg ty_pillars 0, shipped), the 5 name murals 1.0 m lower") && strstr(all, "8 of 8 units placed") && strstr(all, "0 of 0 game pillars: cfg ty_pillars 0") && strstr(all, "-> OK"),
          "rl1f: ty_pillars 0: no pillar, nothing asked, our 8 units placed -> OK");
    check(low == 5 && boxlow == 5 && arrow == 2, "rl1f: ty_pillars 0: the 5 name murals and their boxes 1.0 m lower (read back z -1.0); the Arrowhead and its plinth at their height");
    g_settings.ty_pillars = 1;
    /* rl1f: ty_pillars 1: the name murals at their height (+1.0, on the pillars) */
    Reset();
    Run(60);
    low = 0;
    for (int i = 0; i < DS_TY_UNITS; i++)
        if (TY.unit[i] && !strncmp(kDsTyUnits[i].name, "mural ", 6)) low += fabsf(g_pose[TY.unit[i]][14] - HR.ground - kDsTyUnits[i].z) < 1e-3f;
    check(low == 6 && g_asked == 0, "rl1f: ty_pillars 1: all 6 murals at their own height (the name murals 1.0 m up on the pillars); still no package asked");
    /* rl1d: cfg ty_corner 0: nothing */
    Reset();
    g_settings.ty_corner = 0;
    Run(60);
    check(g_asked == 0 && g_nu == 1 && strstr(all, "THANKYOU corner: off (cfg ty_corner 0)"), "rl1d: ty_corner 0: nothing asked, nothing placed, said");
    g_settings.ty_corner = 1;
    /* rl1d: cfg ty_flag 0: no flag, no pole box, never in KEEPMOVE */
    Reset();
    g_settings.ty_flag = 0;
    Run(60);
    int flags = 0;
    for (int i = 1; i < g_nu; i++) flags += g_alive[i] && g_res[i] == 0xA4FAC0D2EC7417CAull;
    check(flags == 0 && g_nu - 1 == 17 + 7 && g_kmadd == 0 && strstr(all, "no flag (cfg ty_flag 0)") && strstr(all, "17 of 17 units placed") && strstr(all, "7 of 7 collision boxes"),
          "rl1d: ty_flag 0: no flag unit, no pole box, nothing handed to KEEPMOVE, the rest OK");
    g_settings.ty_flag = 1;
    /* rl1d: cfg ty_flag_sm 0: the flag spawned, never handed to KEEPMOVE */
    Reset();
    g_settings.ty_flag_sm = 0;
    Run(80);
    flags = 0;
    for (int i = 1; i < g_nu; i++) flags += g_alive[i] && g_res[i] == 0xA4FAC0D2EC7417CAull;
    check(flags == 1 && g_kmadd == 0 && strstr(all, "NOT kept moving (cfg ty_flag_sm 0): its loop not read") && !strstr(all, "its 12 s loop running"), "rl1d: ty_flag_sm 0: the flag there, never kept moving, its loop not read");
    g_settings.ty_flag_sm = 1;
    /* rl1d: the placing line comes BEFORE the first spawn */
    Reset();
    Run(30);
    check(strstr(all, "THANKYOU placing now: 18 units") != NULL, "rl1d: 'THANKYOU placing now' said before it places");
    /* rl1h (the Tester): a flag unit with fewer nodes than the rig: never read past them, FAIL */
    check(g_past == 0, "rl1h: no read at or past the unit's node count (12 nodes)");
    Reset();
    g_nodes = 5;
    Run(80);
    check(g_past == 0 && strstr(all, "5 scene graph nodes (the SDK name UnitNumSceneGraphItems) (fewer than the 12 of the rig we built); nodes 1..4: 4 read") && strstr(all, "-> FAIL (not the rig we built: its loop not checked)"),
          "rl1h: 5 nodes: only nodes 1..4 read, FAIL (never a false OK)");
    g_nodes = 12;
    /* rl1i: the SDK name does not resolve: the pinned exe 0x2047B0 (its bytes reviewed) gives the count */
    Reset();
    g_sdk = 0;
    g_pin_calls = 0;
    g_past = 0;
    Run(80);
    check(g_pin_calls == 1 && g_past == 0 && strstr(all, "12 scene graph nodes (the pinned exe 0x2047B0); nodes 1..11: 11 read, 11 moved") && strstr(all, "-> OK (its 12 s loop running)"),
          "rl1i: SDK name unresolved: the count from the pinned exe, the loop read back OK");
    /* rl1i: neither: not checked, a WARN, no node read */
    Reset();
    g_pin = 0;
    g_past = 0;
    Run(80);
    check(g_past == 0 && strstr(all, "not checked (node count unavailable: neither the SDK name UnitNumSceneGraphItems nor the pinned exe 0x2047B0 (its bytes differ)) -> WARN") && !strstr(all, "moved over"),
          "rl1i: neither resolves: 'not checked (node count unavailable)' as a WARN, no node read, no FAIL");
    g_sdk = 1;
    g_pin = 1;
    printf("test_ty: %d of %d ok\n", n - fails, n);
    return fails ? 1 : 0;
}
