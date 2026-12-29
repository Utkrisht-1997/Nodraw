// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"

#include <stdlib.h>

static bool is_inside(const Image *image, int x, int y)
{
    return x >= 0 && x < image->width && y >= 0 && y < image->height;
}

bool image_create(Image *image, int width, int height)
{
    // Leaves the image safe to free even if creating it fails.
    *image = (Image){0};

    if (width < 1 || width > IMAGE_MAX_SIZE || height < 1 || height > IMAGE_MAX_SIZE) {
        return false;
    }

    // calloc fills the memory with zeros, which means transparent.
    Color *pixels = calloc((size_t)width * (size_t)height, sizeof(Color));
    if (pixels == NULL) {
        return false;
    }

    *image = (Image){width, height, pixels};
    return true;
}

void image_free(Image *image)
{
    free(image->pixels);
    *image = (Image){0};
}

void image_set(Image *image, int x, int y, Color color)
{
    if (is_inside(image, x, y)) {
        image->pixels[y * image->width + x] = color;
    }
}

Color image_get(const Image *image, int x, int y)
{
    if (!is_inside(image, x, y)) {
        return (Color){0};
    }
    return image->pixels[y * image->width + x];
}
