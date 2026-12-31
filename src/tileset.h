// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_TILESET_H
#define NODRAW_TILESET_H

#include "part.h"

#include <stddef.h>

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

// Writes a TileSet for Godot 4 that knows which tile belongs where. It uses the pictures for game light with this name,
// in the same folder. Returns the length, which is size or more if there was not enough room.
int tileset_write(const char *name, int width, int height, char *text, size_t size);

// Writes a scene for Godot 4 with an empty map to paint on, in the light of the game. It uses the TileSet and the
// height map with this name, and SHEET_SHADER. Shades is how many steps the
// light has. Returns the same.
int tileset_write_map(const char *name, int shades, char *text, size_t size);

#endif
