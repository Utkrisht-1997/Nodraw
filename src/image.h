// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_IMAGE_H
#define NODRAW_IMAGE_H

#include <stdbool.h>
#include <stdint.h>

// Graphics cards of computers can show that. An animation needs it, with all of its shades below each other.
#define IMAGE_MAX_SIZE 16384

typedef struct {
    uint8_t r, g, b, a;
} Color;

// Pixels are stored row by row, starting at the top left.
typedef struct {
    int width;
    int height;
    Color *pixels;
} Image;

// Starts transparent. Returns false if the size is invalid or memory runs out.
// The caller must free the image with image_free.
bool image_create(Image *image, int width, int height);
void image_free(Image *image);

// Outside the image, set does nothing and get returns transparent.
void image_set(Image *image, int x, int y, Color color);
Color image_get(const Image *image, int x, int y);

#endif
