// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_TIMELINE_H
#define NODRAW_TIMELINE_H

#include "graph.h"

// Shows a box for every frame, with a mark where the selected node has keys, or any node if none is selected. Shown is
// the frame in the picture. Returns true if the user goes to another frame.
bool timeline_show(const Graph *graph, int selected, int frames, int shown, int *frame);

#endif
