// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_LAYOUT_H
#define NODRAW_LAYOUT_H

#include "graph.h"
#include "point.h"

// Sizes of the box of a node, for a text size of 16.
#define BOX_WIDTH 140
#define TITLE_HEIGHT 28
#define ROW_HEIGHT 24

// Below its title, a box has one row for every input and then one for every setting.
int setting_count(NodeKind kind);
double box_height(NodeKind kind);

// Fills places with the top left corner of every node's box. Each node is to
// the right of the nodes it needs. Returns the size of the whole drawing.
Point layout_nodes(const Graph *graph, Point places[GRAPH_MAX_NODES]);

#endif
