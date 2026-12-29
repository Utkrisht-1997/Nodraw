// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_EDITOR_H
#define NODRAW_EDITOR_H

#include "layout.h"

typedef struct {
    // The top left corner of every node's box, in the order of the graph.
    Point places[GRAPH_MAX_NODES];
    Point size;
    // The node being dragged, or NO_NODE, and where in its box the mouse holds it.
    int dragged;
    Point grip;
    // The last dragged node is drawn above the others.
    int front;
} Editor;

// Puts all nodes back in their columns. Needed whenever the graph is replaced.
void editor_arrange(Editor *editor, const Graph *graph);

// Shows every node as a box, in the left part of the window. The mouse can drag them.
void show_nodes(Editor *editor, const Graph *graph, float width);

#endif
