// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_RAMP_H
#define NODRAW_RAMP_H

#include "image.h"

#include <stdbool.h>

// How many dark and how many light shades a color can have.
#define RAMP_MOST 8

// A color with its shades: first the dark ones, then the color itself, then the light ones.
typedef struct {
    bool used;
    int darks, lights;
    double mixed; // How much of a shade is a chessboard with the next one, from 0 to 1.
    Color colors[2 * RAMP_MOST + 1];
} Ramp;

// Where the settings of such a color are, seen from the first one. The order comes from files that have only four
// shades, and so do the names: Dark 2 was Darkest. Each color can be -1, and then Nodraw makes it.
enum {
    RAMP_COLOR,
    RAMP_DARK_2,
    RAMP_DARK_1,
    RAMP_LIGHT_1,
    RAMP_SHINE,
    RAMP_DARKS, // How many there are.
    RAMP_LIGHTS,
    RAMP_DARK_3,
    RAMP_LIGHT_2 = RAMP_DARK_3 + RAMP_MOST - 2,
    RAMP_EDGES = RAMP_LIGHT_2 + RAMP_MOST - 1, // Until here, they belong to a palette. 1 is checkered.
    RAMP_WIDTH,
    RAMP_SETTINGS,
};

// Shade 0 is the color itself, -1 is the first dark one, and 1 is the first light one.
int ramp_setting(int shade);

// Makes all colors out of these settings.
Ramp ramp_make(const double *settings);

// Which color this brightness from 0 to 1 has. What faces the viewer always has the color itself.
int ramp_step(const Ramp *ramp, double brightness);

// The same for a pixel of the picture, which can be part of the chessboard between two shades.
int ramp_mixed_step(const Ramp *ramp, double brightness, int x, int y);

// How many colors darker a shadow is, so that it can be seen with many shades too.
int ramp_jump(const Ramp *ramp);

#endif
