// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"

void draw_shape(Image *image, const Shape *shape, Color color)
{
    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            const Point middle = {x + 0.5, y + 0.5};
            if (shape_contains(shape, middle)) {
                image_set(image, x, y, color);
            }
        }
    }
}
