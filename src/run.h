// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_RUN_H
#define NODRAW_RUN_H

#include "graph.h"
#include "image.h"
#include "part.h"
#include "point.h"

// Runs one node, after every node it needs, and gives its image. Returns false
// if it doesn't make an image, a needed input is empty, or memory runs out.
// Hidden nodes keep their place, but are not drawn.
// The caller must free the image with image_free.
bool graph_run(const Graph *graph, int index, Image *image);

// The same, but the image says something else about every pixel. Pixels that are empty in one are empty in all.
bool graph_run_as(const Graph *graph, int index, Drawing drawing, Image *image);

// Puts every result that no other node uses into one picture, the last one in front.
// Nodes that miss a needed input are left out. Returns false if memory runs out.
// The caller must free the image with image_free.
bool graph_run_all(const Graph *graph, Image *image);

// Makes an image of what this node gives, whatever comes after it. For a Group, it is its result. An axis, or a node
// with an input that is still empty, gives an empty image.
bool graph_run_node(const Graph *graph, int index, Image *image);

// The same for all nodes at once, which is much faster than one after the other. Images needs room for all of them.
// Those of groups, and those that would be empty, have no pixels. If wanted isn't NULL, neither have those where it is
// false, which then take no time. Returns false if memory runs out.
// The caller must free all of them with image_free, even after a failure.
bool graph_run_every(const Graph *graph, const bool *wanted, Image *images);

// A Layer node, or a shape that goes through none, and a result that it is part of.
typedef struct {
    int node, result;
} Layer;

// Finds the layers in every result of graph_run_all, except hidden ones. If one is inside
// another, only the outer one counts. Returns how many there are, but never more than max.
int graph_layers(const Graph *graph, Layer *layers, int max);

// Gives the result with only this layer, in its place. Returns false if memory runs out.
// The caller must free the image with image_free.
bool graph_run_layer(const Graph *graph, Layer layer, Image *image);

// Finds the layers of this result only, from back to front, as in graph_layers.
int graph_stack(const Graph *graph, int result, Layer *layers, int max);

// Makes one image for each layer from graph_stack, and one more for what belongs to none of them, such as an outline.
// On top of each other, they are the finished picture. Images needs room for count + 1.
// Returns false if memory runs out. The caller must free all of them with image_free, even after a failure.
bool graph_run_stack(const Graph *graph, int result, const Layer *layers, int count, Image *images);

// Finds where the point of a Rotate node, or the line of an Axis or a Mirror, is in the picture of this result, or in
// that of graph_run_all for NO_NODE. For a Curve, it is where its points are. If it is used more than once,
// there are several. An Axis or a Curve without any use is where its settings say. Returns how many there are, but
// never more than max.
int graph_find_marks(const Graph *graph, int index, int result, Line *marks, int max);

// Finds an empty input that keeps this node from running, its own or one of a node
// it depends on. Returns false if every needed input is connected.
bool graph_find_empty(const Graph *graph, int index, int *node, int *input);

#endif
