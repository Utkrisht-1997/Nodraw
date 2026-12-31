// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PAINT_H
#define NODRAW_PAINT_H

#include "graph.h"
#include "points.h"

// As a multiple of the font size.
#define PAINT_TOOLS_WIDTH 6

// Shows the tools for a Paint node in a column. Each has a key too. Returns true if the user wants to open a picture.
bool paint_show_tools(void);

// Shows the colors of the palette, or some to begin with.
void paint_show_colors(const Graph *graph);
float paint_colors_height(const Graph *graph);

// Makes the brush this many pixels larger, or smaller if it is negative.
void paint_resize(int step);

// Whether a click takes a color out of the picture.
bool paint_picks(void);

// Lets the mouse paint on the picture, which must be the last item and has this size in pixels. Frame is what
// graph_find_marks says. Returns true if something has changed.
bool paint_show(Node *node, Line frame, Screen screen, int width, int height);

// Gives the node another painting.
void paint_set(Node *node, int painting);

// Paints with this color from now on. It is red * 65536 + green * 256 + blue.
void paint_take(int color);

#endif
