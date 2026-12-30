// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_NODES_H
#define NODRAW_NODES_H

#include "graph.h"
#include "sword.h"

// Whoever runs a Shade node puts the canvas size into this setting. People choose it in Output.
#define SHADE_CANVAS (NODE_MAX_SETTINGS - 1)

// The result of a node. Its kind of node decides which one of these is used.
typedef union {
    Object object; // Also for a single part, which has one layer.
    ShadedImage shaded;
    const Palette *palette;
    Image image;
} Value;

// An empty input is NULL. Only parts and palettes can be empty. Returns false if memory runs out.
// The caller must free the output with value_free, even after a failure.
bool node_run(const Node *node, const Value *const inputs[NODE_MAX_INPUTS], Value *output);

// Makes the pixels of an object, with the light of each part. Returns false if memory runs out.
// The caller must free them with shaded_free, even after a failure.
bool object_shade(const Object *object, int canvas, ShadedImage *shaded);

// Kind is the kind of node that made the value.
void value_free(NodeKind kind, Value *value);

#endif
