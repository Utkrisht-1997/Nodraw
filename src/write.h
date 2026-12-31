// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_WRITE_H
#define NODRAW_WRITE_H

#include "graph.h"

// Makes a text that graph_read turns into the same graph, although its nodes may have other numbers.
// The caller must free it with free. If it returns NULL, reason says what can't be saved.
char *graph_write(const Graph *graph, const char **reason);

#endif
