/* Launch gate sample (probe_boot addition): the values the game's own Ship -> Mission switch waits for, read in every
 * state. Names, compare and log text only; no HellForge calls here (offline tests link this file). */
#ifndef DS_GATE_H
#define DS_GATE_H

#include <stddef.h>
#include <stdint.h>

/* Each *_read is 1 when the read worked; a value not read prints as "?". */
typedef struct DsGateSample
{
    uint32_t state;                 /* hf->game_state */
    int load_read, level_read, gen_read, gate_a_read, gate_b_read;
    uint32_t load_phase;            /* Game +0xDA9E8: 2 = mission world loaded (0xAB5DFD writes 2; 0xAD96BC, 0xAC50F1 test it) */
    uint64_t level;                 /* Game +0xAE288: the level generator */
    uint32_t level_gen;             /* level +0x1E4: 3 = ready (0xAD9710 tests it before ChangeState(4)) */
    uint8_t gate_a;                 /* [game.dll+0x347CEE0] +0x702F8 (0xAD96E9: when non-zero, gate_b must be non-zero) */
    uint8_t gate_b;                 /* [game.dll+0x347CEE8] +0x1F8011 */
} DsGateSample;

int DsGateChanged(const DsGateSample* a, const DsGateSample* b);
/* "gate state=3 load=2 level=0x... gen=3 a=0 b=0" ("?" for a value not read). */
void DsGateLine(const DsGateSample* s, char* out, size_t size);
/* 1 when the game's own ship switch (0xAD96B0) would pass its world checks now: state 3, load 2, gen 3, and gate_a 0
 * or gate_b non-zero. Only a log aid: the switch also asks the engine and the menu code. */
int DsGateShipWouldSwitch(const DsGateSample* s);

#endif
