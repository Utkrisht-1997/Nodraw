// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SHADES_H
#define NODRAW_SHADES_H

#include "graph.h"

// Shows the first setting of a Colorize node as a list with all palettes. Taking a ready one, or one of the user, sets
// the colors of the node too. Returns true if something changed.
bool shades_choose(Node *node);

// Shows all palettes, and lets the user make new ones. A click gives one to this node if it is a Colorize node, and
// then this returns true. Index can be NO_NODE.
bool shades_show(Graph *graph, int index);

#endif
