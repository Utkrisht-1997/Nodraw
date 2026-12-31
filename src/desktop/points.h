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

// Where a place of the node is on the screen, and the other way round. Frame is what graph_find_marks says. The second
// returns false if the object is so narrow that every place in it is on one line.
ImVec2 points_show_at(Line frame, Screen screen, Point place);
bool points_find(Line frame, Screen screen, ImVec2 mouse, Point *place);

// Shows the points of a Curve node over the picture, which must be the last item. Frame is what graph_find_marks says.
// The mouse can drag them, and a right click adds or removes some. Returns true if something has changed. Clicked
// becomes false if the click was for a point.
bool points_show(Node *node, Line frame, Screen screen, bool *clicked);

#endif
