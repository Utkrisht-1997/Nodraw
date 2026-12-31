// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_TIMELINE_H
#define NODRAW_TIMELINE_H

#include "animation.h"

// Shows a box for every frame, with a mark where the selected node has keys, or any node for NO_NODE. A right click
// opens a menu for the keys. Shown is the frame in the picture. Returns true if the user goes to another frame or
// changes the keys. Then the graph has to show that frame again. Reason can say why not all of it was possible.
bool timeline_show(Graph *graph, int selected, Timing timing, int shown, int *frame, const char **reason);

#endif
