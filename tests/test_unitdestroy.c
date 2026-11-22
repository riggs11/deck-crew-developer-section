/* test_unitdestroy.c (0.3.0rl1d): the UNITDESTROY wrapper (the real block of work/src/main.c, cut out by tests/extract_unitdestroy.py)
 * on stubs: an alive unit is passed on and logged with its caller; a stale handle (no longer resolving to that unit) and a second
 * destroy of the same unit are NOT passed on and log FAIL; a reused pointer that is alive again is passed on.
 * Build: python tests/extract_unitdestroy.py work/src/main.c T/ud.inc.c; zig cc -std=c11 -I T tests/test_unitdestroy.c */
#include <windows.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef struct HfMod HfMod;
typedef struct { int (*read)(uintptr_t, void*, size_t); void (*log)(HfMod*, const char*, ...); } HfApi;
static int RdS(uintptr_t a, void* o, size_t n) { memcpy(o, (const void*)a, n); return 0; }
static char last[600];
static void LogS(HfMod* m, const char* f, ...) { (void)m; va_list ap; va_start(ap, f); vsnprintf(last, sizeof last, f, ap); va_end(ap); printf("  %s\n", last); }
static const HfApi kApi = {RdS, LogS};
#define HF_API(m) (&kApi)
typedef void (*HfFn_WorldDestroyUnit)(void* world, void* unit);
typedef void* (*HfFn_UnitFromHandle)(uint32_t);
static struct { uint32_t pad[2]; uint32_t h; uint32_t pad2; } g_obj[8];
static int g_alive[8], g_real;
static void RealDestroy(void* w, void* o) { (void)w; int k = (int)(((uintptr_t)o - (uintptr_t)g_obj) / sizeof g_obj[0]); g_alive[k] = 0; g_real++; }
static HfFn_WorldDestroyUnit hf_fn_WorldDestroyUnit(HfMod* m) { (void)m; return RealDestroy; }
static void* Ufh(uint32_t h) { return h > 0 && h < 8 && g_alive[h] ? (void*)&g_obj[h] : NULL; }
static HfFn_UnitFromHandle hf_fn_UnitFromHandle(HfMod* m) { (void)m; return Ufh; }
#include "ud.inc.c"

static int fails, n;
static void check(int ok, const char* what) { n++; if (!ok) { fails++; printf("FAIL %s\n", what); } else printf("ok   %s\n", what); }

int main(void)
{
    HfMod* mod = (HfMod*)(void*)&kApi;
    for (int k = 1; k < 8; k++) { g_obj[k].h = (uint32_t)k; g_alive[k] = 1; }
    HfFn_WorldDestroyUnit d = hf_fn_WorldDestroyUnit(mod); /* the macro: our wrapper */
    check(d == DsDestroyLogged, "hf_fn_WorldDestroyUnit now gives the logging wrapper");
    d(NULL, &g_obj[1]);
    check(g_real == 1 && !g_alive[1] && strstr(last, "UNITDESTROY #1: unit") && strstr(last, "alive, caller dev_section+0x"), "an alive unit: passed on, logged with its caller");
    d(NULL, &g_obj[1]);
    check(g_real == 1 && strstr(last, "no longer resolves to it, destroyed by us before (DOUBLE)") && strstr(last, "-> FAIL: NOT destroyed"), "the same unit again: NOT passed on, DOUBLE, FAIL");
    g_obj[2].h = 5; /* its handle now names another unit */
    d(NULL, &g_obj[2]);
    check(g_real == 1 && strstr(last, "no longer resolves to it") && !strstr(last, "DOUBLE") && strstr(last, "FAIL"), "a stale handle: NOT passed on, FAIL");
    g_alive[1] = 1; /* the pointer reused by a new unit */
    d(NULL, &g_obj[1]);
    check(g_real == 2 && strstr(last, "alive (its pointer reused since an earlier destroy)"), "a reused, alive pointer: passed on, noted");
    check(g_dl_n == 4 && g_dl_bad == 2, "the counts: 4 destroys asked, 2 refused");
    printf("test_unitdestroy: %d of %d ok\n", n - fails, n);
    return fails ? 1 : 0;
}
