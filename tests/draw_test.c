// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"
#include "png.h"

#include <stdio.h>
#include <stdlib.h>

static const Color STEEL = {150, 165, 190, 255};
static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static int count_filled(const Image *image)
{
    int count = 0;
    for (int i = 0; i < image->width * image->height; i++) {
        count += image->pixels[i].a > 0;
    }
    return count;
}

// Corners relative to the sword's centre. Its area is 136 pixels.
static const Point sword[] = {
    {0, -15}, {2.5, -11}, {2.5, 5}, {5.5, 5}, {5.5, 7}, {1.5, 7}, {1.5, 15},
    {-1.5, 15}, {-1.5, 7}, {-5.5, 7}, {-5.5, 5}, {-2.5, 5}, {-2.5, -11},
};

static void draw_sword(Image *image, Point center, double degrees)
{
    Shape turned = {0};
    for (size_t i = 0; i < sizeof(sword) / sizeof(sword[0]); i++) {
        const Point corner = point_rotate(sword[i], (Point){0, 0}, degrees);
        shape_add(&turned, point_move(corner, center.x, center.y));
    }

    const int before = count_filled(image);
    draw_shape(image, &turned, STEEL);
    const int filled = count_filled(image) - before;
    printf("%.0f degrees fills %d pixels\n", degrees, filled);
    check(abs(filled - 136) <= 7, "the sword keeps its size, so it has no gaps");
}

int main(void)
{
    const int scale = 8;
    Image small, large;
    if (!image_create(&small, 128, 32) || !image_create(&large, 128 * scale, 32 * scale)) {
        return 1;
    }

    // The right edge covers less than half of its last pixels, so they stay empty.
    const Shape box = {{{-2, 1}, {2.4, 1}, {2.4, 3}, {-2, 3}}, 4};
    draw_shape(&small, &box, STEEL);
    check(count_filled(&small) == 4, "only the part of a box on the image is drawn");
    draw_shape(&small, &box, (Color){0});
    check(count_filled(&small) == 0, "drawing with a transparent colour erases");

    const double angles[] = {0, 30, 45, 90};
    for (int i = 0; i < 4; i++) {
        draw_sword(&small, (Point){16.5 + 32 * i, 16.5}, angles[i]);
    }

    for (int y = 0; y < large.height; y++) {
        for (int x = 0; x < large.width; x++) {
            image_set(&large, x, y, image_get(&small, x / scale, y / scale));
        }
    }
    check(png_save(&large, OUTPUT_DIR "/swords.png"), "saved " OUTPUT_DIR "/swords.png");

    image_free(&small);
    image_free(&large);
    return failures == 0 ? 0 : 1;
}
