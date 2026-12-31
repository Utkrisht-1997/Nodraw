// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_NOISE_H
#define NODRAW_NOISE_H

#include "point.h"

#include <stdint.h>

// Random patches that have about this width and height. Without any amount, there is no noise.
typedef struct {
    double amount; // From 0 to 1.
    double width, height;
    uint32_t seed;
    int columns, rows; // After so many patches, it starts again. 0 means never.
} Noise;

// From 0 to 1, and similar for points that are near. Always the same for the same seed and point.
double noise_at(const Noise *noise, Point point);

#endif
