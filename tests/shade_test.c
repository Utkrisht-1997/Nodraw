// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"
#include "png.h"
#include "shade.h"
#include "sword.h"

#include <stdio.h>

static const Light TOP_LEFT = {-1, -1, 1};
static const Surface RIDGE = {SURFACE_RIDGE, 0};
static int failures = 0;

static void check(int actual, int expected, const char *description)
{
    printf("%s: %s has step %d\n", actual == expected ? "ok" : "FAILED", description, actual);
    failures += actual != expected;
}

// Each pixel is drawn 8 by 8.
static void draw_shaded(Image *image, const Shape *shape, Surface surface)
{
    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            const Point middle = {(x / 8) + 0.5, (y / 8) + 0.5};
            if (shape_contains(shape, middle)) {
                const int step = shade_step(surface, shape, middle, TOP_LEFT, 4);
                const uint8_t grey = (uint8_t)(60 + 60 * step);
                image_set(image, x, y, (Color){grey, grey, grey, 255});
            }
        }
    }
}

int main(void)
{
    const Shape box = {{{0, 0}, {10, 0}, {10, 20}, {0, 20}}, 4};
    const Surface flat = {SURFACE_FLAT, 0};
    check(shade_step(RIDGE, &box, (Point){2, 10}, TOP_LEFT, 4), 3, "the left slope");
    check(shade_step(RIDGE, &box, (Point){5, 2}, TOP_LEFT, 4), 3, "the top slope");
    check(shade_step(RIDGE, &box, (Point){8, 10}, TOP_LEFT, 4), 0, "the right slope");
    check(shade_step(RIDGE, &box, (Point){5, 18}, TOP_LEFT, 4), 0, "the bottom slope");
    check(shade_step(flat, &box, (Point){5, 10}, TOP_LEFT, 4), 2, "a flat surface");
    check(shade_step(RIDGE, &box, (Point){8, 10}, (Light){1, 0, 1}, 4), 3, "the right slope, lit from the right");
    check(shade_step(flat, &box, (Point){5, 10}, (Light){0, 0, 1}, 4), 3, "a flat surface, lit from the front");
    check(shade_step(RIDGE, &box, (Point){2, 10}, (Light){0, 0, 1}, 4), 2, "a slope, lit from the front");
    check(shade_step(flat, &box, (Point){5, 10}, (Light){0, 0, -1}, 4), 0, "a flat surface, lit from behind");

    Image image;
    if (!image_create(&image, 128 * 8, 32 * 8)) {
        return 1;
    }
    const Shape ball = shape_move(pommel_shape((Pommel){22}), 16, 5);
    draw_shaded(&image, &ball, (Surface){SURFACE_ROUND, 11});

    const Sword sword = {{26, 5, 4, 0.1}, {11, 2}, {8, 3}, {5}};
    const Surface surfaces[SWORD_PARTS] = {
        RIDGE, {SURFACE_BEVEL, 1}, {SURFACE_ROUND, 1.5}, {SURFACE_ROUND, 2.5},
    };
    Shape parts[SWORD_PARTS];
    sword_shapes(sword, parts);
    const double angles[] = {45, 135, 225};
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < SWORD_PARTS; j++) {
            const Shape turned = shape_rotate(parts[j], (Point){0, 0}, angles[i]);
            const Shape placed = shape_move(turned, 48 + 32 * i, 16);
            draw_shaded(&image, &placed, surfaces[j]);
        }
    }
    const bool saved = png_save(&image, OUTPUT_DIR "/shaded.png");
    printf("%s: saved %s\n", saved ? "ok" : "FAILED", OUTPUT_DIR "/shaded.png");
    image_free(&image);
    return failures == 0 && saved ? 0 : 1;
}
