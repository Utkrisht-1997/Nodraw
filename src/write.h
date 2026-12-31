// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_WRITE_H
#define NODRAW_WRITE_H

#include "graph.h"

// Makes a text that graph_read turns into the same graph, although its nodes may have other numbers.
// Originals can be NULL. If not, graph_read_all also finds them, and what was copied from them.
// The caller must free it with free. Returns NULL if there is not enough memory.
char *graph_write(const Graph *graph, const Graph *originals);

#endif
