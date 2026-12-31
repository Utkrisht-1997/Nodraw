// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_TILESET_H
#define NODRAW_TILESET_H

#include "part.h"

#define TILESET_COLUMNS 8
#define TILESET_ROWS 6

// The neighbors of a tile, clockwise. A mask has a bit for each one that is there.
enum {
    NEIGHBOR_TOP,
    NEIGHBOR_TOP_RIGHT,
    NEIGHBOR_RIGHT,
    NEIGHBOR_BOTTOM_RIGHT,
    NEIGHBOR_BOTTOM,
    NEIGHBOR_BOTTOM_LEFT,
    NEIGHBOR_LEFT,
    NEIGHBOR_TOP_LEFT,
    NEIGHBOR_COUNT,
};

// Fills masks with the neighbors of every tile, in the order of the picture. A corner only counts if both sides next
// to it are there, so there are 47 different ones. Returns their number.
int tileset_masks(int masks[TILESET_COLUMNS * TILESET_ROWS]);

// Makes all tiles from the ground and its borders at the top, right, bottom and left. NULL is turned from another one.
// Corner is a radius, and canvas is one tile. Returns false if memory runs out. Free the image with image_free.
bool tileset_draw(const Object *fill, const Object *const borders[4], int corner, Canvas canvas, Drawing drawing,
    Image *image);

#endif
