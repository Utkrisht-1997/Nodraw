// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_INSPECTOR_H
#define NODRAW_INSPECTOR_H

#include "editor.h"

// Shows all settings of a node that do something, and returns true if one changed.
bool show_settings(Graph *graph, int index);

// Shows only the shades of its color, from the brightest to the darkest one, with the buttons to add and remove them.
bool show_shades(Graph *graph, int index);

// Shows the settings of the selected node in the current window. Those of a group are what it shows from inside.
// Returns true if one changed.
bool inspector_show(Editor *editor, Graph *graph);

#endif
