/* The boot probe (part probe_boot): read-only checks that route A's ship preconditions sit where the research says
 * in this game build. Names, samples and log text only; no HellForge calls here (offline tests link this file). */
#ifndef DS_PROBE_H
#define DS_PROBE_H

#include <stddef.h>
#include <stdint.h>

/* The game's own state names (game.dll name table at rva 0x2147F30, build 25480438): 0 None .. 8 PrepareDebugMission.
 * "?" past the table. */
const char* DsStateName(uint32_t state);
/* 1 for a state the game has no handler for (7, 8) or past the table: never expected. */
int DsStateUnexpected(uint32_t state);

/* One look at the ship's values. Each *_read is 1 when the read worked; a value not read prints as "?". */
typedef struct DsShipSample
{
    int host_read, stage_read, seed_read, model_read, code_read;
    uint32_t host;      /* LocalUser +0x159C8 (u32; Khi: 1 = host) */
    uint32_t stage;     /* LocalUser +0x159CC (u32; Khi: 0 = no transition running) */
    uint64_t seed_ovr;  /* Game +0xB0 (read as u64, width unknown; Khi: 0 = no seed override) */
    int model_ok;       /* [Game +0x15118 + 0x20] == Game + 0xD32F0 */
    int code_ok;        /* game.dll+0xAD9501 holds the ship hellpod launch bytes */
} DsShipSample;

/* 1 when any value (or whether it could be read) differs. */
int DsShipChanged(const DsShipSample* a, const DsShipSample* b);
/* "ship host=1 stage=0 seed_ovr=0x0 model_ok=1 code_ok=1" ("?" for a value not read). */
void DsShipLine(const DsShipSample* s, char* out, size_t size);
/* The probe's one verdict, from the first sample after 3 s on the ship (main.c): OK when every value was read, code_ok and model_ok are 1,
 * host is 1 (solo is host), stage 0 and seed_ovr 0. Returns 1 for OK. why: the first check that failed (static text). */
int DsShipVerdict(const DsShipSample* s, const char** why);

#endif
