// SPDX-License-Identifier: GPL-3.0-or-later
#include "previews.h"

#include "picture.h"
#include "run.h"
#include "sign.h"

void previews_clear(Previews *previews)
{
    for (int i = 0; i < GRAPH_MAX_NODES; i++) {
        drop_texture(previews->pictures[i]);
        previews->pictures[i] = NULL;
        previews->signs[i] = 0;
    }
}

// Cuts out a square around what is in the picture, or small things would only be dots. It is at least a third of the
// picture, so that small still looks small. The caller must free the result, but only if this returns true.
static bool cut_out(const Image *image, Image *square)
{
    int left = image->width, top = image->height, right = 0, bottom = 0;
    for (int i = 0; i < image->width * image->height; i++) {
        if (image->pixels[i].a > 0) {
            left = SDL_min(left, i % image->width);
            right = SDL_max(right, i % image->width + 1);
            top = SDL_min(top, i / image->width);
            bottom = SDL_max(bottom, i / image->width + 1);
        }
    }
    const int least = SDL_max(image->width, image->height) / 3;
    const int size = SDL_max(least, SDL_max(right - left, bottom - top)) + 2;
    if (right == 0 || !image_create(square, size, size)) {
        return false;
    }
    const int x = (left + right - size) / 2, y = (top + bottom - size) / 2;
    for (int i = top; i < bottom; i++) {
        for (int j = left; j < right; j++) {
            image_set(square, j - x, i - y, image->pixels[i * image->width + j]);
        }
    }
    return true;
}

// Keeps every picture that is still right, maybe for a node that has another number now. Tells which ones are missing.
static void keep_known(Previews *previews, const Graph *graph, bool *missing)
{
    Previews before = *previews;
    SDL_zeroa(previews->pictures);
    SDL_zeroa(previews->signs);
    const bool signs = graph_sign(graph, previews->signs);
    for (int i = 0; i < graph->count; i++) {
        const uint64_t sign = signs ? previews->signs[i] : 1;
        // Most nodes keep their number.
        int from = before.signs[i] == sign ? i : 0;
        while (from < GRAPH_MAX_NODES && before.signs[from] != sign) {
            from++;
        }
        missing[i] = from == GRAPH_MAX_NODES;
        if (!missing[i]) {
            previews->pictures[i] = before.pictures[from];
            before.pictures[from] = NULL;
            before.signs[from] = 0;
        }
    }
    previews_clear(&before);
}

void previews_update(Previews *previews, SDL_Renderer *renderer, const Graph *graph)
{
    const bool drags = SDL_GetMouseState(NULL, NULL) != 0;
    if (!previews->old || (drags && previews->needed > 10)) {
        return;
    }
    const Uint64 start = SDL_GetTicks();
    Image images[GRAPH_MAX_NODES];
    bool missing[GRAPH_MAX_NODES];
    keep_known(previews, graph, missing);
    const bool ran = graph_run_every(graph, missing, images);
    for (int i = 0; i < graph->count; i++) {
        Image square;
        if (ran && images[i].pixels != NULL && cut_out(&images[i], &square)) {
            previews->pictures[i] = make_texture(renderer, &square);
            image_free(&square);
        }
        image_free(&images[i]);
    }
    if (!ran) {
        previews_clear(previews);
    }
    previews->old = false;
    previews->needed = SDL_GetTicks() - start;
}
