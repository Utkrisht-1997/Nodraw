// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_COLORS_H
#define NODRAW_COLORS_H

#include "graph.h"
#include "image.h"

#include <stddef.h>

// Gives every pixel the color of the graph that looks most like its own. Nothing changes without
// any colors, or if they are only offered.
void colors_limit(const Graph *graph, Image *image);

// Adds a color as red * 65536 + green * 256 + blue. Returns false if it is there already, or there is no room.
bool colors_add(Graph *graph, int color);
void colors_remove(Graph *graph, int index);

// Adds all colors of a picture that aren't there already, until there is no room.
void colors_collect(Graph *graph, const Image *image);

// Reads a .hex file, which has one color such as ff8800 in each line, and takes it instead of the old colors. Returns
// false, changing nothing, if there is no color in it or something else.
bool colors_read(Graph *graph, const char *text);

// Writes such a file. Returns the length, which is size or more if there was not enough room.
int colors_write(const Graph *graph, char *text, size_t size);

#endif
