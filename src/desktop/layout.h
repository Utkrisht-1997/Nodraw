// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_LAYOUT_H
#define NODRAW_LAYOUT_H

#include "graph.h"
#include "point.h"

// Sizes of the box of a node, for a text size of 16.
#define BOX_WIDTH 140
#define TITLE_HEIGHT 28
#define ROW_HEIGHT 24
#define PICTURE_SIZE 64

// Below its title, a box has one row for every input dot. The settings are in the Inspector.
// Combine always shows a free dot after its last connection, unless it is full.
// Settings that do nothing right now are left out. This is the number up to the last
// one that does something.
// Next to a few dots, there is room for a small picture. Below many of them, it has a row of its own.
int dot_count(const Node *node);
int setting_count(const Node *node);

// Whether the user can add shades to its color.
bool has_own_shades(const Node *node);

// Some kinds have settings in between that do nothing.
bool setting_is_used(const Node *node, int setting);
double box_height(const Node *node);

// A group has the dots of what is inside.
int count_dots(const Graph *graph, int box);
double find_height(const Graph *graph, int box);

// Says whether boxes have room for a small picture. They do at first.
void layout_set_pictures(bool shown);

// Gives the top left corner of the square for the picture, from the corner of the box. Returns false if there is none.
bool find_picture_place(const Graph *graph, int box, Point *place);

// Whether the box around a node can have this setting too. The points of the curve can't.
bool setting_is_showable(const Node *node, int setting);

// Finds a setting that a group shows. Returns false if it shows fewer.
bool find_shown(const Graph *graph, int box, int number, int *node, int *setting);

// Fills places with the top left corner of every node's box. Each node is to
// the right of the nodes it needs. Returns the size of the whole drawing.
Point layout_nodes(const Graph *graph, Point places[GRAPH_MAX_NODES]);

#endif
