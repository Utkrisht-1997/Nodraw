// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_CURVE_H
#define NODRAW_CURVE_H

#include "graph.h"
#include "part.h"

// Makes the shape of a Curve node, a line with a width or a filled shape. The curve goes through all of its points.
Part curve_part(const Node *node);

// Adds a point between the two that are next to this place, or at an end of a line that is nearer. Returns false if the
// node has no room for more.
bool curve_add(Node *node, Point place);

// Returns false, changing nothing, if there would be only one point left.
bool curve_remove(Node *node, int index);

#endif
