/* Read-backs: verdicts and log text. No HellForge calls here (see ds_readback.h). */
#include <math.h>
#include <stdio.h>
#include "ds_readback.h"

float DsRbDistance(const float a[3], const float b[3])
{
    float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

int DsRbFloorVerdict(const DsRbFloorFound* f, uint64_t want_resource, const float want[3], float* distance,
                     const char** why)
{
    *distance = f->has_pos ? DsRbDistance(f->pos, want) : -1.0f;
    if (!f->descriptor) *why = "no such entity now (never made, or removed)";
    else if (f->resource != want_resource) *why = "another resource than asked";
    else if (!f->unit || f->unit == 0xFFFFFFFFu) *why = "no unit (nothing to draw)";
    else if (!f->has_pos) *why = "its unit's position is not readable";
    else if (!(*distance <= DS_RB_FLOOR_NEAR)) *why = "not where it was asked for";
    else { *why = NULL; return 1; }
    return 0;
}

void DsRbFloorLine(const char* name, uint32_t entity, float t, const DsRbFloorFound* f, int ok, float distance,
                   const char* why, char* out, size_t size)
{
    char pos[64], res[40], verdict[96];
    if (f->has_pos) snprintf(pos, sizeof pos, "at (%.2f, %.2f, %.2f) %.2f m from asked", f->pos[0], f->pos[1], f->pos[2],
        distance);
    else snprintf(pos, sizeof pos, "position ?");
    if (!f->descriptor) snprintf(res, sizeof res, "no descriptor");
    else snprintf(res, sizeof res, "resource %016llx", (unsigned long long)f->resource);
    if (ok) snprintf(verdict, sizeof verdict, "OK");
    else snprintf(verdict, sizeof verdict, "FAIL (%s)", why ? why : "?");
    snprintf(out, size, "FLOOR check (%.0f s): %s entity %u: %s, unit %u, %s, spawn event %s -> %s", t,
        name ? name : "?", entity, res, f->unit, pos, f->spawn_event ? "yes" : "no", verdict);
}

int DsRbTimerVerdict(float left0, float left1, uint8_t paused, const char** why)
{
    if (!(fabsf(left1 - left0) < DS_RB_TIMER_STILL)) { *why = "the countdown kept running"; return 0; }
    if (paused != 1) { *why = "pause byte not set"; return 0; }
    *why = NULL;
    return 1;
}

int DsRbGodVerdict(int32_t before, int32_t after) { return after >= before; }

uint32_t DsRbMapSlot(uint32_t key, uint32_t multiplier, uint32_t capacity, uint32_t i)
{
    if (!capacity) return 0;
    uint32_t start = key * multiplier;
    return (uint32_t)(start + i) % capacity;
}

int DsRbHostile(uint32_t mask) { return (mask & 0xEu) != 0; }
