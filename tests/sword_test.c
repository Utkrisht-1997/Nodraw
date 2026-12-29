// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"
#include "png.h"
#include "sword.h"

#include <stdio.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

// True if the edges at this height are half_width away from the middle.
static bool has_half_width(const Shape *shape, double y, double half_width)
{
    const double margin = 0.05;
    return shape_contains(shape, (Point){half_width - margin, y})
        && shape_contains(shape, (Point){margin - half_width, y})
        && !shape_contains(shape, (Point){half_width + margin, y})
        && !shape_contains(shape, (Point){-half_width - margin, y});
}

int main(void)
{
    const Shape parts[] = {
        blade_shape((Blade){.length = 26, .width = 5, .tip_length = 6, .taper = 0.1}),
        guard_shape((Guard){.width = 11, .thickness = 2}),
        handle_shape((Handle){.length = 8, .width = 3}),
        pommel_shape((Pommel){.size = 5}),
    };
    const Color colors[] = {
        {150, 165, 190, 255}, {225, 175, 60, 255}, {130, 80, 50, 255}, {225, 175, 60, 255},
    };

    check(has_half_width(&parts[0], 3, 1.125), "the tip widens evenly");
    check(has_half_width(&parts[0], 6, 2.25), "the blade is 10% narrower at the tip");
    check(has_half_width(&parts[0], 25.9, 2.5), "the blade is full width at its base");
    check(has_half_width(&parts[1], 1, 5.5), "the guard has the right width");
    check(has_half_width(&parts[2], 7.9, 1.5), "the handle has the right size");
    check(has_half_width(&parts[3], 2.5, 2.5), "the pommel is widest in the middle");
    check(has_half_width(&parts[3], 0.5, 1.5), "the pommel is round");

    const Shape dagger = blade_shape((Blade){.length = 4, .width = 4, .tip_length = 9});
    check(has_half_width(&dagger, 2, 1), "a tip longer than the blade is shortened");

    const int scale = 8;
    Image small, large;
    if (!image_create(&small, 64, 30) || !image_create(&large, 64 * scale, 30 * scale)) {
        return 1;
    }
    for (int i = 0; i < 4; i++) {
        Shape placed = {0};
        for (int j = 0; j < parts[i].count; j++) {
            shape_add(&placed, point_move(parts[i].points[j], 8.5 + 16 * i, 2));
        }
        draw_shape(&small, &placed, colors[i]);
    }
    for (int y = 0; y < large.height; y++) {
        for (int x = 0; x < large.width; x++) {
            image_set(&large, x, y, image_get(&small, x / scale, y / scale));
        }
    }
    check(png_save(&large, OUTPUT_DIR "/parts.png"), "saved " OUTPUT_DIR "/parts.png");

    image_free(&small);
    image_free(&large);
    return failures == 0 ? 0 : 1;
}
