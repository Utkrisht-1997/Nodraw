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

// Returns the key of a setting at this frame, or the last one before it, or else its first one. NULL if it has none.
const Key *key_find(const Node *node, int setting, int frame);

// After the user has changed something at this frame, makes keys for that. Settings without keys only get some if all
// is true. Then they also get one at the first frame, so that they are as before there. Before is the graph before the
// change. Returns false if a node has no room for more keys.
bool animation_record(Graph *graph, const Graph *before, int frame, bool all);

// Changes all settings that have keys to their values at this frame. Between two keys, they are calculated.
void animation_show(Graph *graph, Timing timing, int frame);

#endif
