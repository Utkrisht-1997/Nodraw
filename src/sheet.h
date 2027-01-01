// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SHEET_H
#define NODRAW_SHEET_H

#include "graph.h"
#include "image.h"
#include "part.h"

#include <stddef.h>

// The file with the light for Godot, which must be in the same folder as the scene.
#define SHEET_SHADER "nodraw_light.gdshader"
// The same for the script that throws a shadow on the ground, and for the shader that it needs.
#define SHEET_SCRIPT "nodraw_picture.gd"
#define SHEET_SHADOW "nodraw_shadow.gdshader"

// How many frames are next to each other in a sheet, and how many rows there are. Foot is where a frame touches the
// ground: the last row with a pixel, or 0.
typedef struct {
    int columns, rows, foot;
} Sheet;

// Makes one picture with every frame of the animation. The rows are full from left to right. Returns false if a frame
// can't be made or memory runs out. The caller must free the image with image_free.
bool sheet_draw(const Graph *graph, int result, Drawing drawing, Image *image, Sheet *sheet);

// Makes one picture with every shade of the sheet, so that a game can choose the one for its light. The darkest is at
// the top, and there are as many as sheet_shades says. If an object has its own number of shades, there are more than
// eight, and the last one is DRAW_STEP_COUNTS. If something is
// checkered, the one before it is DRAW_STEP_WIDTHS. The rest is as in sheet_draw.
bool sheet_draw_shades(const Graph *graph, int result, Image *image);

// Writes a scene for Godot 4 that shows the picture in the light of the game, or plays the animation. It uses the
// pictures for game light with this name, in the same folder. Returns the length, which is size or more if there was
// not enough room.
int sheet_write(const Graph *graph, Sheet sheet, const char *name, char *text, size_t size);

// How many steps the light in Godot must have, to look like the picture here.
int sheet_shades(const Graph *graph);

#endif
