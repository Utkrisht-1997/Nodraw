// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_RUN_H
#define NODRAW_RUN_H

#include "graph.h"
#include "image.h"

// Runs one node, after every node it needs, and gives its image. Returns false
// if it doesn't make an image, a needed input is empty, or memory runs out.
// Hidden nodes keep their place, but are not drawn.
// The caller must free the image with image_free.
bool graph_run(const Graph *graph, int index, Image *image);

// Puts every result that no other node uses into one picture, the last one in front.
// Nodes that miss a needed input are left out. Returns false if memory runs out.
// The caller must free the image with image_free.
bool graph_run_all(const Graph *graph, Image *image);

// Finds an empty input that keeps this node from running, its own or one of a node
// it depends on. Returns false if every needed input is connected.
bool graph_find_empty(const Graph *graph, int index, int *node, int *input);

#endif
