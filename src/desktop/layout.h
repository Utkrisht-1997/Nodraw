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
// Settings that do nothing right now are left out. They are always the last ones.
// Next to a few dots, there is room for a small picture. Below many of them, it has a row of its own.
int dot_count(const Node *node);
int setting_count(const Node *node);
double box_height(const Node *node);

// A group has the dots of what is inside.
int count_dots(const Graph *graph, int box);
double find_height(const Graph *graph, int box);

// Says whether boxes have room for a small picture. They do at first.
void layout_set_pictures(bool shown);

// Gives the top left corner of the square for the picture, from the corner of the box. Returns false if there is none.
bool find_picture_place(const Graph *graph, int box, Point *place);

// How many settings of a node the box around it can have too. The curve can't.
int count_showable(const Node *node);

// Finds a setting that a group shows. Returns false if it shows fewer.
bool find_shown(const Graph *graph, int box, int number, int *node, int *setting);

// Fills places with the top left corner of every node's box. Each node is to
// the right of the nodes it needs. Returns the size of the whole drawing.
Point layout_nodes(const Graph *graph, Point places[GRAPH_MAX_NODES]);

#endif
