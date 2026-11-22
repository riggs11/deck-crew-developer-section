#include "ds_keys.h"

uint64_t DsKeyId(uint32_t ctx, uint32_t slot) { return ((uint64_t)slot << 32) | ctx; }

int DsKeyEatList(const DsSettings* s, uint32_t out[DS_KEY_EAT_MAX])
{
    const int want[DS_KEY_EAT_MAX] = {s->eat_key1, s->eat_key2, s->eat_key3, s->eat_key4};
    int n = 0;
    for (int i = 0; i < DS_KEY_EAT_MAX; i++)
    {
        if (want[i] <= 0 || want[i] >= DS_KEY_SLOTS) continue;
        int dup = 0;
        for (int j = 0; j < n; j++) dup |= out[j] == (uint32_t)want[i];
        if (!dup) out[n++] = (uint32_t)want[i];
    }
    return n;
}

int DsKeyChanges(const uint8_t* prev, const uint8_t* now, int n, int* out, int max)
{
    int count = 0;
    for (int i = 0; i < n; i++)
        if (prev[i] != now[i])
        {
            if (count < max) out[count] = i;
            count++;
        }
    return count;
}
