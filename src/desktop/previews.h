// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PREVIEWS_H
#define NODRAW_PREVIEWS_H

#include "graph.h"

#include <SDL3/SDL.h>

// The small pictures in the nodes.
typedef struct {
    // Of what each node gives, or NULL.
    SDL_Texture *pictures[GRAPH_MAX_NODES];
    // What they were made from, as in graph_sign, or 0 if there is none yet.
    uint64_t signs[GRAPH_MAX_NODES];
    // Whether something has changed since they were made.
    bool old;
    // The Group they are for, or NO_NODE. Those in other ones can't be seen, so they aren't made.
    int inside;
    // Whether there was no time for all of them, so that the next frame has to go on.
    bool more;
    // How many milliseconds all of them took.
    Uint64 needed;
} Previews;

// Makes those again that have changed. If that takes long, it only makes some, and the others the next time. While the
// mouse drags something, this waits if it would take too long.
void previews_update(Previews *previews, SDL_Renderer *renderer, const Graph *graph, int inside);

// Frees all pictures.
void previews_clear(Previews *previews);

#endif
