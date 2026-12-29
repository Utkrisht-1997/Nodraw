// SPDX-License-Identifier: GPL-3.0-or-later
#include "outline.h"

#include <string.h>

static bool is_filled(const Image *image, int x, int y)
{
    return image_get(image, x, y).a > 0;
}

// The caller must free the copy with image_free.
static bool copy_image(Image *copy, const Image *image)
{
    if (!image_create(copy, image->width, image->height)) {
        return false;
    }
    const size_t pixel_count = (size_t)image->width * image->height;
    memcpy(copy->pixels, image->pixels, pixel_count * sizeof(Color));
    return true;
}

static int count_sides(const Image *image, int x, int y)
{
    return is_filled(image, x - 1, y) + is_filled(image, x + 1, y)
        + is_filled(image, x, y - 1) + is_filled(image, x, y + 1);
}

static int count_corners(const Image *image, int x, int y)
{
    return is_filled(image, x - 1, y - 1) + is_filled(image, x + 1, y - 1)
        + is_filled(image, x - 1, y + 1) + is_filled(image, x + 1, y + 1);
}

bool outline_add(Image *image, Color color)
{
    // Read from a copy, or each new outline pixel would get an outline too.
    Image original;
    if (!copy_image(&original, image)) {
        return false;
    }

    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            if (!is_filled(&original, x, y) && count_sides(&original, x, y) > 0) {
                image_set(image, x, y, color);
            }
        }
    }

    image_free(&original);
    return true;
}

bool loose_pixels_remove(Image *image)
{
    // Without a copy, removing one pixel could make the next one look loose.
    Image original;
    if (!copy_image(&original, image)) {
        return false;
    }

    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            if (count_sides(&original, x, y) == 0 && count_corners(&original, x, y) <= 1) {
                image_set(image, x, y, (Color){0});
            }
        }
    }

    image_free(&original);
    return true;
}
