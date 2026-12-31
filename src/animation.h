// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_ANIMATION_H
#define NODRAW_ANIMATION_H

#include "graph.h"

// What Output says about time. With a single frame, nothing moves.
typedef struct {
    int frames;
    double speed; // Frames in a second.
    bool repeats; // After the last frame comes the first one again.
} Timing;

Timing animation_timing(const Graph *graph);

// Adds a key to a node, or replaces the one of this setting at this frame. Frames count from 0. Returns false if there
// is no room for more.
bool key_set(Node *node, Key key);

// Changes all settings that have keys to their values at this frame. Between two keys, they are calculated.
void animation_show(Graph *graph, Timing timing, int frame);

#endif
