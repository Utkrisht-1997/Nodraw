// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PART_H
#define NODRAW_PART_H

#include "image.h"
#include "shade.h"

typedef enum {
    MATERIAL_STEEL,
    MATERIAL_GOLD,
    MATERIAL_LEATHER,
    MATERIAL_COUNT,
} Material;

#define PALETTE_SHADES 4

// Each material has its own shades, from darkest to brightest.
typedef struct {
    Color colors[MATERIAL_COUNT][PALETTE_SHADES];
} Palette;

extern const Palette PALETTE_CLASSIC;
extern const Palette PALETTE_FIRE;

typedef struct {
    Shape shape;
    Surface surface;
    Material material;
} Part;

void part_draw(Image *image, const Part *part, Light light, const Palette *palette);

#endif
