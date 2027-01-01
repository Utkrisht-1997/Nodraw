// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_HISTORY_H
#define NODRAW_HISTORY_H

#include "graph.h"

#define HISTORY_MAX 200
// So many nodes fit into all steps together, which is about 300 MB. Of large drawings, there are fewer steps then.
#define HISTORY_MAX_NODES 100000

// How everything was after one change. Nodes holds those of the graph and then the originals.
typedef struct {
    Node *nodes;
    int count, original_count;
    char *text; // What a file would be, to find out whether something has changed.
    int inside; // The group that was open just before the next change, or NO_NODE.
    int colors[GRAPH_MAX_COLORS], color_count; // The palette.
    bool only_offered;
} Step;

// Steps before now can be undone, and those after it can be done again. Starts as {0}.
// The caller must free it with history_clear.
typedef struct {
    Step steps[HISTORY_MAX];
    int count, now;
} History;

void history_clear(History *history);

// Adds a step if something has changed. Then nothing can be done again anymore. When it is full, the
// oldest steps are lost. Does nothing if there is not enough memory.
void history_add(History *history, const Graph *graph, const Graph *originals, int inside);

// Direction is -1 to undo and 1 to do it again.
bool history_can_go(const History *history, int direction);

// Fills in how everything was then. Returns false, changing nothing, if there is no such step.
bool history_go(History *history, int direction, Graph *graph, Graph *originals, int *inside);

#endif
