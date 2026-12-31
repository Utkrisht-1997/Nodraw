// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_VARIATIONS_H
#define NODRAW_VARIATIONS_H

#include "graph.h"

#include <SDL3/SDL.h>

#define VARIATION_COUNT 12

typedef struct {
    SDL_Texture *pictures[VARIATION_COUNT]; // Those that aren't made yet are NULL.
    int page;                               // Every page has its own seeds.
} Variations;

typedef enum {
    CHOICE_NONE,
    CHOICE_TAKE, // One of them, with this seed.
    CHOICE_SAVE, // All that are shown.
    CHOICE_CLOSE,
} Choice;

// Has to be called after the graph has changed.
void variations_clear(Variations *variations);

// The seed of the first one that is shown.
uint32_t variations_first(const Variations *variations);

// Shows variations of the graph in the left part of the window. Makes only one more each time, so that the window
// doesn't stop for a slow graph. Returns what the user wants.
Choice variations_show(Variations *variations, SDL_Renderer *renderer, const Graph *graph, float width, int brightness,
    uint32_t *seed);

#endif
