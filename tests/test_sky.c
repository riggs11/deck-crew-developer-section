/* test_sky.c (0.3.0rl1a): the release dome, the real block of work/src/main.c (tests/extract_sky.py cuts it into sky.inc.c) on stubs:
 *   - the release table: day / proc_day / proc_day_dim only (no panorama);
 *   - "day": base_environments asked once (behind the memory gate), the dome spawned only when the dome AND the texture
 *     e0f3fbd53f36c064 resolve; read back: the unit, node 0, the texture; the JOBS sky dome line names it;
 *   - the texture not resident within 10 s -> proc_day, said once; the next ship tries day again;
 *   - cfg sky_fb 1 -> proc_day at once, nothing asked; `skydome fb on | off` switches live;
 *   - the memory gate refusing: nothing asked, the fallback after 10 s.
 * Build: python tests/extract_sky.py work/src/main.c $TEMP/sky.inc.c; zig cc -std=c11 -I$TEMP tests/test_sky.c */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef struct HfMod HfMod;
typedef struct { int (*read)(uintptr_t, void*, size_t); void (*log)(HfMod*, const char*, ...); } HfApi;
static int RdS(uintptr_t a, void* o, size_t n) { memcpy(o, (const void*)a, n); return 0; }
static char last[700], all[60000];
static void LogS(HfMod* m, const char* f, ...) { (void)m; va_list ap; va_start(ap, f); vsnprintf(last, sizeof last, f, ap); va_end(ap); printf("  %s\n", last); strncat(all, last, sizeof all - strlen(all) - 2); strcat(all, "\n"); }
static const HfApi kApi = {RdS, LogS};
#define HF_API(m) (&kApi)
#define F2K_UNIT_TYPE 0xE0A48D0BE9A7453Full
#define PLAT_LIFT 0.02f
enum { PLAT_IDLE, PLAT_DONE };
static struct { float m[16]; int phase; } P = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 100, 200, 600, 1}, PLAT_DONE};
static struct { float az, el, inten; } HL9;
static struct { int mode; } HLT;
static int HlApply(HfMod* m, int mode) { (void)m; (void)mode; return 1; }
static struct { int sky_fb; } g_settings;
static struct { uint32_t pad[2]; uint32_t h; uint32_t pad2; } g_obj[64];
static uint64_t g_res[64];
static float g_at[64][3];
static int g_alive[64], g_nu = 1, g_tex, g_asked, g_gate = 1;
static void* g_world = (void*)0x1000;
static void* FpWorld(HfMod* m) { (void)m; return g_world; }
typedef void* (*HfFn_WorldSpawnUnit)(void*, uint64_t*, const uint64_t*, const float*, int, int, int, int);
static void* SpawnS(void* w, uint64_t* res, const uint64_t* name, const float* pose, int a, int b, int c, int d)
{
    (void)w; (void)name; (void)a; (void)b; (void)c; (void)d;
    int k = g_nu++;
    g_obj[k].h = (uint32_t)k; g_res[k] = *res; memcpy(g_at[k], pose + 12, 12); g_alive[k] = 1;
    return &g_obj[k];
}
static HfFn_WorldSpawnUnit hf_fn_WorldSpawnUnit(HfMod* m) { (void)m; return SpawnS; }
typedef void (*HfFn_WorldDestroyUnit)(void*, void*);
static void DestroyS(void* w, void* o) { (void)w; int k = (int)(((uintptr_t)o - (uintptr_t)g_obj) / sizeof g_obj[0]); if (k > 0 && k < 64) g_alive[k] = 0; }
static HfFn_WorldDestroyUnit hf_fn_WorldDestroyUnit(HfMod* m) { (void)m; return DestroyS; }
typedef void* (*HfFn_UnitFromHandle)(uint32_t);
static void* UfhS(uint32_t h) { return h > 0 && h < 64 && g_alive[h] ? (void*)&g_obj[h] : NULL; }
static HfFn_UnitFromHandle hf_fn_UnitFromHandle(HfMod* m) { (void)m; return UfhS; }
static int FpNode0(HfMod* m, uint32_t h, float q[3]) { (void)m; if (!g_alive[h]) return 0; memcpy(q, g_at[h], 12); return 1; }
static int PpCanGet(HfMod* m, uint64_t t, uint64_t n)
{
    (void)m;
    if (t == 0xCD4238C6A0C69E32ull && n == 0xE0F3FBD53F36C064ull) return g_tex;
    return t == F2K_UNIT_TYPE;
}
static void PpRequest(HfMod* m, uint64_t id, const char* n) { (void)m; (void)n; if (id == 0x715DCC69BF13ACB0ull) g_asked++; }
static int LgMemOk(HfMod* m, const char** why, uint64_t* c, uint64_t* a) { (void)m; *why = "test refusal"; *c = *a = 0; return g_gate; }
#include "sky.inc.c"

static int fails, n;
static void check(int ok, const char* what) { n++; if (!ok) { fails++; printf("FAIL %s\n", what); } else printf("ok   %s\n", what); }
static int Live(uint64_t res) { int c = 0; for (int i = 1; i < g_nu; i++) c += g_alive[i] && g_res[i] == res; return c; }
static int Alive(void) { int c = 0; for (int i = 1; i < g_nu; i++) c += g_alive[i]; return c; }
static void Run(int ticks) { for (int i = 0; i < ticks; i++) SkDomeTick(NULL, 0.1f); }
#define DAY 0xA3F82C2D53731B06ull
#define PROC 0xE1DD830691AECEE4ull

int main(void)
{
    check(SK_DOMES == 3 && !strcmp(kSkDomes[0].name, "day") && kSkDomes[0].unit == DAY && kSkDomes[1].unit == PROC && kSkDomes[2].unit == 0x327EE54EF3D5DB63ull,
          "the release table: day / proc_day / proc_day_dim only");
    /* the texture resident after 3 s */
    g_tex = 0;
    Run(30);
    check(g_asked == 1 && Alive() == 0, "day: base_environments asked once; no dome while the texture is not resident (3 s)");
    g_tex = 1;
    Run(2);
    check(Live(DAY) == 1 && Alive() == 1 && strstr(all, "the game's sky texture e0f3fbd53f36c064 in the engine -> OK") && strstr(all, "JOBS sky dome: live day a3f82c2d53731b06"),
          "day spawned once the texture resolved; read back (unit, node 0, the texture); the JOBS line names it");
    Run(50);
    check(g_asked == 1 && Alive() == 1, "once: no second ask, no second dome");
    /* the next ship: the texture never comes */
    SkDomeLeave(NULL);
    check(Alive() == 0, "leaving the ship: the dome destroyed");
    all[0] = 0;
    g_tex = 0;
    Run(120);
    check(Live(PROC) == 1 && Live(DAY) == 0 && g_asked == 2, "not resident in 10 s -> proc_day (our generated sky), asked again this ship");
    check(strstr(all, "-> the fallback proc_day") && strstr(all, "JOBS sky dome: live proc_day e1dd830691aecee4 (the fallback") && strstr(all, "our own sky texture (no package)"), "the fallback said, once; read back");
    Run(50);
    check(Alive() == 1, "the fallback once");
    SkDomeLeave(NULL);
    check(SKD.want == SK_DAY, "the next ship tries day again");
    /* cfg sky_fb 1 */
    all[0] = 0;
    g_settings.sky_fb = 1;
    g_tex = 1;
    int asked = g_asked;
    Run(12);
    check(Live(PROC) == 1 && Live(DAY) == 0 && g_asked == asked && strstr(all, "(cfg sky_fb 1)"), "cfg sky_fb 1: proc_day at once, nothing asked");
    /* `skydome fb off` -> day (resident) */
    SkDomeCommand(NULL, "t", "fb off");
    Run(3);
    check(Live(DAY) == 1 && Live(PROC) == 0 && !g_settings.sky_fb, "skydome fb off: proc_day destroyed, day spawned");
    SkDomeCommand(NULL, "t", "fb on");
    Run(3);
    check(Live(PROC) == 1 && Live(DAY) == 0 && g_settings.sky_fb, "skydome fb on: back to proc_day");
    SkDomeCommand(NULL, "t", "n_glacier");
    check(strstr(last, "day | proc_day | proc_day_dim | off | list") || strstr(last, "-> skydome day | proc_day | proc_day_dim"), "a panorama name is unknown in the release");
    /* the memory gate refuses */
    g_settings.sky_fb = 0; /* the cfg back to 0 (as a restart would read it) */
    SkDomeLeave(NULL);
    g_gate = 0;
    g_tex = 0;
    all[0] = 0;
    asked = g_asked;
    Run(120);
    check(g_asked == asked && strstr(all, "base_environments NOT asked: the memory gate refuses") && Live(PROC) == 1, "the gate refuses: not asked, the fallback after 10 s");
    printf("test_sky: %d of %d ok\n", n - fails, n);
    return fails ? 1 : 0;
}
