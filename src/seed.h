// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SEED_H
#define NODRAW_SEED_H

#include <stdint.h>

// Picks a value for one setting of the node with this name. The same seed, name
// and setting always give the same value, on every computer. If from and to are
// whole numbers, so is the value, and both can be picked. From must not be larger.
double seed_pick(uint32_t seed, const char *name, int name_length, int setting, double from, double to);

// A number from 0 up to, but never quite, 1 for every place in a grid.
double seed_place(uint32_t seed, int x, int y);

#endif
