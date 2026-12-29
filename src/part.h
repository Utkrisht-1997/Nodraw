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

// Step goes from 0 (darkest) to PALETTE_SHADES - 1 (brightest).
typedef struct {
    bool filled;
    Material material;
    int step;
} ShadedPixel;

// A picture that is shaded but has no colours yet. Pixels are stored in rows.
typedef struct {
    int width, height;
    ShadedPixel *pixels;
} ShadedImage;

// Starts empty. Returns false if the size is not allowed or memory runs out.
// The caller must free it with shaded_free.
bool shaded_create(ShadedImage *shaded, int width, int height);
void shaded_free(ShadedImage *shaded);

// Covers what was there before.
void part_shade(ShadedImage *shaded, const Part *part, Light light);

// Pixels of the image where nothing is shaded are left alone.
void shaded_color(const ShadedImage *shaded, const Palette *palette, Image *image);

#endif
