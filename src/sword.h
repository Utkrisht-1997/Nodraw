// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SWORD_H
#define NODRAW_SWORD_H

#include "shape.h"

// Sizes are in pixels. Each shape hangs down from (0, 0), its top middle.

// A taper of 0.1 makes the blade 10% narrower where the tip begins.
typedef struct {
    double length, width, tip_length, taper;
} Blade;

typedef struct {
    double width, thickness;
} Guard;

typedef struct {
    double length, width;
} Handle;

typedef struct {
    double size;
} Pommel;

Shape blade_shape(Blade blade);
Shape guard_shape(Guard guard);
Shape handle_shape(Handle handle);
Shape pommel_shape(Pommel pommel);

#endif
