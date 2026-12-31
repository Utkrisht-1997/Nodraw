// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_CURVE_H
#define NODRAW_CURVE_H

#include "graph.h"
#include "part.h"

// Makes the shape of a Curve node, a line with a width or a filled shape. The curve goes through all of its points.
Part curve_part(const Node *node);

#endif
