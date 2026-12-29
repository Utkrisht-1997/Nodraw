// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SWORD_H
#define NODRAW_SWORD_H

#include "part.h"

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

// The same shapes, with their surfaces and materials.
Part blade_part(Blade blade);
Part guard_part(Guard guard);
Part handle_part(Handle handle);
Part pommel_part(Pommel pommel);

typedef struct {
    Blade blade;
    Guard guard;
    Handle handle;
    Pommel pommel;
} Sword;

#define SWORD_PARTS 4

// Joins any four parts from top to bottom, with (0, 0) in the middle. Each part
// must hang down from (0, 0) and look the same on its left and right side.
void sword_assemble(Part parts[SWORD_PARTS]);

// Makes the parts of a sword and joins them.
void sword_parts(Sword sword, Part parts[SWORD_PARTS]);
void sword_shapes(Sword sword, Shape shapes[SWORD_PARTS]);

// Turns the sword and puts its middle within a pixel of center. It lines up
// with the pixels, so the guard and pommel look the same wherever they land.
void sword_place(Part parts[SWORD_PARTS], Point center, double degrees);

#endif
