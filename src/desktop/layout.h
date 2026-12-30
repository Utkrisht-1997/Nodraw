// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_LAYOUT_H
#define NODRAW_LAYOUT_H

#include "graph.h"
#include "point.h"

// Sizes of the box of a node, for a text size of 16.
#define BOX_WIDTH 140
#define TITLE_HEIGHT 28
#define ROW_HEIGHT 24

// Below its title, a box has one row for every input dot and then one for every setting.
// Combine always shows a free dot after its last connection, unless it is full.
// Settings that do nothing right now are left out. They are always the last ones.
int dot_count(const Node *node);
int setting_count(const Node *node);
double box_height(const Node *node);

// Fills places with the top left corner of every node's box. Each node is to
// the right of the nodes it needs. Returns the size of the whole drawing.
Point layout_nodes(const Graph *graph, Point places[GRAPH_MAX_NODES]);

#endif
