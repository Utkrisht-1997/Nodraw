// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SETTINGS_H
#define NODRAW_SETTINGS_H

#include "graph.h"

// Shows one setting of a node, with its name inside the slider. Returns true if it
// changed.
bool show_setting(Graph *graph, int index, int setting);

// Shows a slider for every setting of every node. Returns true if one changed.
bool show_settings(Graph *graph);

#endif
