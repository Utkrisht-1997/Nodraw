// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PICTURE_H
#define NODRAW_PICTURE_H

#include "image.h"

#include <SDL3/SDL.h>

// Returns NULL if there is no memory for it. Free it with drop_texture.
SDL_Texture *make_texture(SDL_Renderer *renderer, const Image *image);

// Use this instead of SDL_DestroyTexture, because the current frame may still have to draw it. NULL is fine.
void drop_texture(SDL_Texture *texture);

// Frees all of these. Must be called when the frame is on the screen.
void free_dropped_textures(void);

// Draws a picture into the current window, on squares that show where it is empty. Before is a pale one behind it, or
// NULL. Zoom is the size of a pixel.
void draw_picture(SDL_Texture *picture, SDL_Texture *before, float left, float top, float zoom, int brightness);

// Draws a picture into this area of the current window, as large as it fits.
void draw_small_picture(SDL_Texture *picture, float left, float top, float width, float height);

#endif
