// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_ANIMATION_H
#define NODRAW_ANIMATION_H

#include "graph.h"

#define MAX_STATES 4

// What Output says about time. With a single frame, nothing moves.
typedef struct {
    int frames;
    double speed; // Frames in a second.
    bool repeats; // After the last frame comes the first one again.
    // The frames are the states of a button instead. Each one is like the first, except for its own keys.
    bool states;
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

// These work with the keys of one node and everything inside of it, or with all keys for NO_NODE.
// Returns the way of the keys at this frame, or -1 if there are none or they are different.
int animation_get_way(const Graph *graph, int index, int frame);
void animation_set_way(Graph *graph, int index, int frame, KeyWay way);
bool animation_has_keys(const Graph *graph, int index, int frame);

// What has keys looks at the second frame as it does at the first one now. Returns false if there was no room for all.
bool animation_copy(Graph *graph, int index, Timing timing, int from, int to);

// Removes the keys at this frame, or at every frame for -1. A single key that is left goes too, because it moves
// nothing. The setting keeps its value.
void animation_remove(Graph *graph, int index, int frame);

// Changes all settings that have keys to their values at this frame. Between two keys, they are calculated.
void animation_show(Graph *graph, Timing timing, int frame);

#endif
