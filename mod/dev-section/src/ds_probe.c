/* The boot probe's names, samples and log text. No HellForge calls here (see ds_probe.h). */
#include <stdio.h>
#include "ds_probe.h"

static const char* const kStateNames[] = {"None", "Splash", "TitleScreen", "Ship", "Mission", "PrepareShip",
    "PrepareMission", "PrepareTestLevel", "PrepareDebugMission"};
enum { kStateCount = sizeof kStateNames / sizeof kStateNames[0] };

const char* DsStateName(uint32_t state) { return state < kStateCount ? kStateNames[state] : "?"; }

int DsStateUnexpected(uint32_t state) { return state > 6; }

int DsShipChanged(const DsShipSample* a, const DsShipSample* b)
{
    return a->host_read != b->host_read || a->stage_read != b->stage_read || a->seed_read != b->seed_read
        || a->model_read != b->model_read || a->code_read != b->code_read
        || (a->host_read && a->host != b->host) || (a->stage_read && a->stage != b->stage)
        || (a->seed_read && a->seed_ovr != b->seed_ovr) || (a->model_read && a->model_ok != b->model_ok)
        || (a->code_read && a->code_ok != b->code_ok);
}

static void U32(char* out, size_t size, int read, uint32_t v)
{
    if (read) snprintf(out, size, "%u", v);
    else snprintf(out, size, "?");
}

void DsShipLine(const DsShipSample* s, char* out, size_t size)
{
    char host[16], stage[16], seed[24], model[4], code[4];
    U32(host, sizeof host, s->host_read, s->host);
    U32(stage, sizeof stage, s->stage_read, s->stage);
    if (s->seed_read) snprintf(seed, sizeof seed, "0x%llx", (unsigned long long)s->seed_ovr);
    else snprintf(seed, sizeof seed, "?");
    U32(model, sizeof model, s->model_read, (uint32_t)(s->model_ok != 0));
    U32(code, sizeof code, s->code_read, (uint32_t)(s->code_ok != 0));
    snprintf(out, size, "ship host=%s stage=%s seed_ovr=%s model_ok=%s code_ok=%s", host, stage, seed, model, code);
}

int DsShipVerdict(const DsShipSample* s, const char** why)
{
    if (!s->code_read) *why = "launch code not readable";
    else if (!s->code_ok) *why = "code_ok=0: ship launch code differs from the research";
    else if (!s->host_read || !s->stage_read) *why = "LocalUser +0x159C8/+0x159CC not readable";
    else if (!s->seed_read || !s->model_read) *why = "Game +0xB0/+0x15138 not readable";
    else if (!s->model_ok) *why = "model_ok=0: ship planet model not at Game +0xD32F0";
    else if (s->host != 1) *why = "host flag is not 1 in a solo session";
    else if (s->stage != 0) *why = "stage is not 0 on arrival";
    else if (s->seed_ovr != 0) *why = "seed_ovr is not 0 on arrival";
    else { *why = NULL; return 1; }
    return 0;
}
