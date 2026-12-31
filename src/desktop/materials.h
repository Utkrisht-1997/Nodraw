// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_MATERIALS_H
#define NODRAW_MATERIALS_H

#include "graph.h"

#include <SDL3/SDL.h>

// Must come before the others, which make small pictures.
void materials_start(SDL_Renderer *renderer);

// Shows the first setting of a Material node as a list with all materials. Taking a ready one, or one of the user, sets
// the colors and the surface of the node too. Returns true if something changed.
bool materials_choose(Node *node);

// Shows all materials, and lets the user make new ones. A click gives one to this node if it is a Material node, and
// then this returns true. Index can be NO_NODE.
bool materials_show(Graph *graph, int index);

// Frees all pictures.
void materials_clear(void);

#endif
