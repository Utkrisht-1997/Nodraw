// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PAINT_H
#define NODRAW_PAINT_H

#include "graph.h"
#include "points.h"

// Shows the tools for a Paint node: what the mouse does, the color and the size. The colors are those of the palette,
// or some to begin with. Large says whether the large view is open, and a button changes that.
// Returns true if the user wants to open a picture.
bool paint_show_tools(const Graph *graph, bool *large);

// Lets the mouse paint on the picture, which must be the last item and has this size in pixels. Frame is what
// graph_find_marks says. Returns true if something has changed.
bool paint_show(Node *node, Line frame, Screen screen, int width, int height);

// Gives the node another painting.
void paint_set(Node *node, int painting);

// Paints with this color from now on. It is red * 65536 + green * 256 + blue.
void paint_take(int color);

#endif
