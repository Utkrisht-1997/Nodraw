// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SIGN_H
#define NODRAW_SIGN_H

#include "graph.h"

#include <stdint.h>

// Gives each node a number made from everything that its picture depends on: its settings, those of all nodes before
// it, and the size and colors of the picture. So if the number is the same as before, the picture is too. It is never
// 0. Signs needs room for all nodes. Returns false if the lines make a loop.
bool graph_sign(const Graph *graph, uint64_t *signs);

#endif
