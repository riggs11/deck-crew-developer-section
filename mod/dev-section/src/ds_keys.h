/* ship_keys: the ship's UI keys (R = Acquisitions, Q, Z, C) eaten while in the ship room, Esc kept (Code Research
 * research/code/ship-move.md 7f). The action ids, the eat list from the cfg and the probe's change list.
 * No HellForge calls here (offline tests link this file). */
#ifndef DS_KEYS_H
#define DS_KEYS_H

#include <stdint.h>
#include "ds_settings.h"

#define DS_KEY_SLOTS 0x61   /* action slots per context (frames of 0x20 bytes) */
#define DS_KEY_EAT_MAX 4    /* cfg eat_key1 .. eat_key4 */

/* ConsumeAction's id: (slot << 32) | context. */
uint64_t DsKeyId(uint32_t ctx, uint32_t slot);

/* The context-0 slots to eat from the cfg (eat_key1..4: 1 .. DS_KEY_SLOTS-1, 0 = none), duplicates dropped, in cfg
 * order. Returns how many. */
int DsKeyEatList(const DsSettings* s, uint32_t out[DS_KEY_EAT_MAX]);

/* The slots whose frame byte changed between prev and now (n slots each), at most max, into out. Returns how many
 * changed in all (may be more than max). */
int DsKeyChanges(const uint8_t* prev, const uint8_t* now, int n, int* out, int max);

#endif
