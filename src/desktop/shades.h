// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SHADES_H
#define NODRAW_SHADES_H

#include "graph.h"

// Shows the first setting of a Colorize node as a list with all palettes. Taking a ready one sets the colors of
// the node too. Returns true if something changed.
bool shades_choose(Node *node);

#endif
