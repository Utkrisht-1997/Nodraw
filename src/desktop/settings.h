// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SETTINGS_H
#define NODRAW_SETTINGS_H

#include "graph.h"

// The first of the four heights of Material.
#define FIRST_HEIGHT 3

// Shows one setting of a node, with its name at the left, and the name of the node too if it is
// shown somewhere else. Returns true if it changed.
bool show_setting(Graph *graph, int index, int setting, bool elsewhere);

// Shows the four heights of a Material node as a curve with points that can be dragged.
// Returns true if one of them changed.
bool show_curve(Graph *graph, int index, float width, float height);

// Shows whether a setting can vary, and in which range. For the menu of a node. Returns true if that changed.
bool show_range(Graph *graph, int index, int setting);

// Lets the user write a name, of at most this size. Returns true if the button Keep next to it was clicked.
bool show_keep(char *name, size_t size);

#endif
