// SPDX-License-Identifier: GPL-3.0-or-later
#include "outline.h"

#include <string.h>

static bool is_filled(const Image *image, int x, int y)
{
    return image_get(image, x, y).a > 0;
}

bool outline_add(Image *image, Color color)
{
    // Read from a copy, or each new outline pixel would get an outline too.
    Image original;
    if (!image_create(&original, image->width, image->height)) {
        return false;
    }
    const size_t pixel_count = (size_t)image->width * image->height;
    memcpy(original.pixels, image->pixels, pixel_count * sizeof(Color));

    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            const bool beside_art = is_filled(&original, x - 1, y) || is_filled(&original, x + 1, y)
                || is_filled(&original, x, y - 1) || is_filled(&original, x, y + 1);
            if (beside_art && !is_filled(&original, x, y)) {
                image_set(image, x, y, color);
            }
        }
    }

    image_free(&original);
    return true;
}
