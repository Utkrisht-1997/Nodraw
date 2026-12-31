// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_POINTS_H
#define NODRAW_POINTS_H

#include "graph.h"

#include <dcimgui.h>

// Where a picture is on the screen, and how large its pixels are.
typedef struct {
    ImVec2 corner;
    float zoom;
} Screen;

// Shows the points of a Curve node over the picture, which must be the last item. Frame is what graph_find_marks says.
// The mouse can drag them, and a right click adds or removes some. Returns true if something has changed. Clicked
// becomes false if the click was for a point.
bool points_show(Node *node, Line frame, Screen screen, bool *clicked);

#endif
