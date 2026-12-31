// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PALETTE_H
#define NODRAW_PALETTE_H

#include "graph.h"

#include <SDL3/SDL.h>

typedef enum {
    PALETTE_SAME,
    PALETTE_CHANGED,
    PALETTE_COLLECT, // Take the colors of the picture.
} PaletteChange;

// Shows the only colors that the picture may have, and lets the user change them. Asks for a file itself. The answer
// comes later, as an event with ANSWER_COLORS or ANSWER_SAVE_COLORS.
PaletteChange palette_show(SDL_Window *window, Graph *graph);

// Return false if that isn't possible. SDL_GetError then says why.
bool palette_open(Graph *graph, const char *path);
bool palette_save(const Graph *graph, const char *path);

#endif
