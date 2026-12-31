// SPDX-License-Identifier: GPL-3.0-or-later
#include "seed.h"

#include <math.h>

// One step of the FNV-1a hash.
static uint32_t add_byte(uint32_t hash, uint32_t byte)
{
    return (hash ^ byte) * 16777619u;
}

// Without this, similar names and seeds would give similar values.
// The steps and numbers are those of the MurmurHash3 finaliser.
static uint32_t mix(uint32_t hash)
{
    hash = (hash ^ (hash >> 16)) * 0x85ebca6bu;
    hash = (hash ^ (hash >> 13)) * 0xc2b2ae35u;
    return hash ^ (hash >> 16);
}

double seed_pick(uint32_t seed, const char *name, int name_length, int setting, double from, double to)
{
    uint32_t hash = 2166136261u;
    for (int shift = 0; shift < 32; shift += 8) {
        hash = add_byte(hash, (seed >> shift) & 255);
    }
    for (int i = 0; i < name_length; i++) {
        hash = add_byte(hash, (unsigned char)name[i]);
    }
    hash = add_byte(hash, (uint32_t)setting);

    // From 0 up to, but never quite, 1.
    const double fraction = mix(hash) / 4294967296.0;
    if (from == floor(from) && to == floor(to)) {
        return from + floor(fraction * (to - from + 1));
    }
    return from + fraction * (to - from);
}

double seed_place(uint32_t seed, int x, int y)
{
    return mix(mix(mix(seed) + (uint32_t)x) + (uint32_t)y) / 4294967296.0;
}
