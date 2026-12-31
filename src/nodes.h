// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_NODES_H
#define NODRAW_NODES_H

#include "graph.h"
#include "part.h"

// A line through this point. At 0 degrees, it goes straight up.
typedef struct {
    Point point;
    double degrees;
} Axis;

// The result of a node. Its kind of node decides which one of these is used.
typedef union {
    Object object; // Also for a single part, which has one layer.
    Image image;
    Axis axis;
} Value;

// An empty input is NULL. Only a part or an axis can be empty. Returns false if memory runs out.
// The caller must free the output with value_free, even after a failure.
bool node_run(const Node *node, const Value *const inputs[NODE_MAX_INPUTS], Value *output);

// Makes the pixels of an object, with the light of each part. Returns false if memory runs out.
// The caller must free them with shaded_free, even after a failure.
bool object_shade(const Object *object, Canvas canvas, ShadedImage *shaded);

// Makes the pixels of an object, without an outline. Returns false if memory runs out.
// The caller must free them with image_free, even after a failure.
bool object_draw(const Object *object, Canvas canvas, Drawing drawing, Image *image);

// Adds where the marks of the visible layers are in the picture to the ones that are already in there. Returns
// how many there are now, but never more than max.
int object_marks(const Object *object, Canvas canvas, Line *marks, int count, int max);

// Kind is the kind of node that made the value.
void value_free(NodeKind kind, Value *value);

#endif
