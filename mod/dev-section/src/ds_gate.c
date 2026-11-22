/* Launch gate sample: compare and log text. No HellForge calls here (see ds_gate.h). */
#include <stdio.h>
#include "ds_gate.h"

int DsGateChanged(const DsGateSample* a, const DsGateSample* b)
{
    return a->state != b->state || a->load_read != b->load_read || a->level_read != b->level_read
        || a->gen_read != b->gen_read || a->gate_a_read != b->gate_a_read || a->gate_b_read != b->gate_b_read
        || (a->load_read && a->load_phase != b->load_phase) || (a->level_read && a->level != b->level)
        || (a->gen_read && a->level_gen != b->level_gen) || (a->gate_a_read && a->gate_a != b->gate_a)
        || (a->gate_b_read && a->gate_b != b->gate_b);
}

static void Num(char* out, size_t size, int read, unsigned long long v, int hex)
{
    if (!read) snprintf(out, size, "?");
    else if (hex) snprintf(out, size, "0x%llx", v);
    else snprintf(out, size, "%llu", v);
}

void DsGateLine(const DsGateSample* s, char* out, size_t size)
{
    char load[24], level[24], gen[24], a[8], b[8];
    Num(load, sizeof load, s->load_read, s->load_phase, 0);
    Num(level, sizeof level, s->level_read, s->level, 1);
    Num(gen, sizeof gen, s->gen_read, s->level_gen, 0);
    Num(a, sizeof a, s->gate_a_read, s->gate_a, 0);
    Num(b, sizeof b, s->gate_b_read, s->gate_b, 0);
    snprintf(out, size, "gate state=%u load=%s level=%s gen=%s a=%s b=%s", s->state, load, level, gen, a, b);
}

int DsGateShipWouldSwitch(const DsGateSample* s)
{
    return s->state == 3 && s->load_read && s->load_phase == 2 && s->gen_read && s->level_gen == 3
        && s->gate_a_read && (s->gate_a == 0 || (s->gate_b_read && s->gate_b != 0));
}
