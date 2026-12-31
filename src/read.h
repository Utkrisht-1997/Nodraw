// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_READ_H
#define NODRAW_READ_H

#include "graph.h"

#include <stdint.h>

typedef struct {
    int line;
    char message[160];
} ReadError;

// Builds a graph from a text with one node on each line, such as
// "turned = Rotate sword degrees 45". A node can only use nodes above it.
// The nodes between "blade = Group" and a line with only "end" are inside of that group. They can
// also use nodes outside of it. In there, "show bar width" puts that setting on the box of the group.
// A ? is a free dot, as in "fire = Cut ? ball". "hide blade" closes an eye, and "hide sword 2" that of the
// second object of a Combine. "attach sword 2 above 1 distance 3" attaches it to the first one.
// "place blade 120 -40" tells where the box of a node is.
// "result steel" tells which node gives the result of the group around it, if it is not the last one.
// "connect turned 1 blade" makes a line to a node that comes later, once both are there. "open sword 3" is a
// dot of a Combine that the group around it shows, even without a line.
// After the name of a group, these can also have a node inside of it, as in "hide blade tip".
// The seed picks a value for every range, such as "degrees 30 to 60".
// Returns false and fills in the error if something in the text is wrong.
bool graph_read(Graph *graph, const char *text, uint32_t seed, ReadError *error);

// Also reads the originals, which are between "originals" and "end". Behind them, "from guard_2 plank = guard plank"
// tells what a node was copied from, and "own guard_2 plank width eye" what differs from it. Inside of them, the
// same lines are about originals that were copied from others.
bool graph_read_all(Graph *graph, Graph *originals, const char *text, uint32_t seed, ReadError *error);

#endif
