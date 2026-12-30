// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SETTINGS_H
#define NODRAW_SETTINGS_H

#include "graph.h"

// The first of the four heights of Material, which are its last settings.
#define FIRST_HEIGHT 3

// Shows one setting of a node, with its name inside the slider. Returns true if it
// changed.
bool show_setting(Graph *graph, int index, int setting);

// Shows the four heights of a Material node as a curve with points that can be dragged.
// Returns true if one of them changed.
bool show_curve(Graph *graph, int index, float width, float height);

#endif
