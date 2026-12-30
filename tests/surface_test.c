// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"
#include "png.h"
#include "surface.h"
#include "sword.h"

#include <math.h>
#include <stdio.h>

static const Surface FLAT = {SURFACE_FLAT, 0};
static const Surface RIDGE = {SURFACE_RIDGE, 0};
static const Surface ROUND = {SURFACE_ROUND, 5};
static const Surface BEVEL = {SURFACE_BEVEL, 2};
// Up to a rim, and down again in the middle.
static const Surface OWN = {SURFACE_OWN, 3, {0, 1, 1, 0.5}};
static int failures = 0;

static void check(double actual, double expected, const char *description)
{
    const bool passed = fabs(actual - expected) < 0.000001;
    printf("%s: %s is %.2f high\n", passed ? "ok" : "FAILED", description, actual);
    failures += !passed;
}

// Brighter means higher. Each pixel is 8 by 8, so slopes are easy to see.
static void draw_heights(Image *image, const Shape *shape, Surface surface, double highest)
{
    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            const Point middle = {(x / 8) + 0.5, (y / 8) + 0.5};
            if (shape_contains(shape, middle)) {
                const double height = surface_height(surface, shape, middle);
                const uint8_t grey = (uint8_t)(50 + 200 * height / highest);
                image_set(image, x, y, (Color){grey, grey, grey, 255});
            }
        }
    }
}

int main(void)
{
    const Shape box = {{{0, 0}, {10, 0}, {10, 20}, {0, 20}}, 4};
    check(surface_height(FLAT, &box, (Point){3, 10}), 0, "a flat surface");
    check(surface_height(RIDGE, &box, (Point){3, 10}), 3, "a ridge 3 from the edge");
    check(surface_height(RIDGE, &box, (Point){5, 10}), 5, "a ridge in the middle");
    check(surface_height(RIDGE, &box, (Point){5, 18}), 2, "a ridge 2 from the end");
    check(surface_height(BEVEL, &box, (Point){1, 10}), 1, "the slope of a bevel");
    check(surface_height(BEVEL, &box, (Point){4, 10}), 2, "the top of a bevel");
    check(surface_height(ROUND, &box, (Point){1, 10}), 3, "a round surface 1 from the edge");
    check(surface_height(ROUND, &box, (Point){5, 10}), 5, "the top of a round surface");
    check(surface_height(RIDGE, &box, (Point){12, 10}), 0, "a point outside");
    check(surface_height(OWN, &box, (Point){0.5, 10}), 1.5, "halfway to the second point of a curve");
    check(surface_height(OWN, &box, (Point){1.5, 10}), 3, "between two points of the same height");
    check(surface_height(OWN, &box, (Point){2.5, 10}), 2.25, "halfway to the last point");
    check(surface_height(OWN, &box, (Point){5, 10}), 1.5, "everything after the last point");
    check(surface_height((Surface){SURFACE_OWN, 0, {1, 1, 1, 1}}, &box, (Point){5, 10}), 0, "a curve without a size");

    const Shape turned = shape_rotate(box, (Point){0, 0}, 30);
    const Point same_spot = point_rotate((Point){3, 10}, (Point){0, 0}, 30);
    check(surface_height(RIDGE, &turned, same_spot), 3, "the first ridge spot after turning");

    const Shape letter_l = {{{0, 0}, {4, 0}, {4, 16}, {20, 16}, {20, 20}, {0, 20}}, 6};
    check(surface_height(RIDGE, &letter_l, (Point){2, 16}), 2, "level with an inner corner");

    Shape joined = box;
    joined.joined[2] = true;
    check(surface_height(RIDGE, &joined, (Point){5, 18}), 5, "a ridge near a joined end");
    const Shape blade = blade_shape((Blade){.length = 20, .width = 4, .tip_length = 4});
    check(surface_height(RIDGE, &blade, (Point){0, 19.5}), 2, "a blade next to its guard");
    const Shape handle = handle_shape((Handle){.length = 8, .width = 3});
    check(surface_height(RIDGE, &handle, (Point){0, 0.5}), 1.5, "a handle next to its guard");
    check(surface_height(RIDGE, &handle, (Point){0, 7.5}), 1.5, "a handle next to its pommel");

    Image image;
    if (!image_create(&image, 100 * 8, 32 * 8)) {
        return 1;
    }
    const Surface kinds[] = {FLAT, RIDGE, ROUND, BEVEL, OWN};
    for (int i = 0; i < 5; i++) {
        const Shape placed = shape_move(box, 4 + 13 * i, 6);
        draw_heights(&image, &placed, kinds[i], 5);
    }

    const Sword sword = {{26, 5, 4, 0.1}, {11, 2}, {8, 3}, {5}};
    const Surface surfaces[SWORD_PARTS] = {
        RIDGE, {SURFACE_BEVEL, 1}, {SURFACE_ROUND, 1.5}, {SURFACE_ROUND, 2.5},
    };
    Shape parts[SWORD_PARTS];
    sword_shapes(sword, parts);
    for (int i = 0; i < SWORD_PARTS; i++) {
        const Shape diagonal = shape_rotate(parts[i], (Point){0, 0}, 45);
        const Shape placed = shape_move(diagonal, 84, 16);
        draw_heights(&image, &placed, surfaces[i], 2.5);
    }
    const bool saved = png_save(&image, OUTPUT_DIR "/heights.png");
    printf("%s: saved %s\n", saved ? "ok" : "FAILED", OUTPUT_DIR "/heights.png");
    image_free(&image);
    return failures == 0 && saved ? 0 : 1;
}
