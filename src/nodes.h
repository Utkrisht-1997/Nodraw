// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_NODES_H
#define NODRAW_NODES_H

#include "graph.h"
#include "sword.h"

// The result of a node. Its kind of node decides which one of these is used.
typedef union {
    Part part;
    Part object[SWORD_PARTS];
} Value;

// Every input the node has must be given. Returns false if this kind of node
// can't run yet.
bool node_run(const Node *node, const Value *const inputs[NODE_MAX_INPUTS], Value *output);

#endif
