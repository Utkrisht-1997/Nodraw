// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape.h"

#include <stdio.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

// Clockwise from the tip: right side going down, then left side going up.
static const Point sword_corners[] = {
    {6.5, 0},
    {9, 3}, {9, 10}, {11, 10}, {11, 12}, {8, 12}, {8, 16},
    {5, 16}, {5, 12}, {2, 12}, {2, 10}, {4, 10}, {4, 3},
};

static void print_shape(const Shape *shape, int width, int height)
{
    printf("\n");
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            // The middle of the pixel decides for the whole pixel.
            const Point middle = {x + 0.5, y + 0.5};
            printf("%c ", shape_contains(shape, middle) ? '#' : '.');
        }
        printf("\n");
    }
    printf("\n");
}

int main(void)
{
    Shape sword = {0};
    check(!shape_contains(&sword, (Point){0, 0}), "an empty shape contains nothing");

    for (size_t i = 0; i < sizeof(sword_corners) / sizeof(sword_corners[0]); i++) {
        shape_add(&sword, sword_corners[i]);
    }
    check(shape_contains(&sword, (Point){6.5, 5}), "the middle of the blade is inside");
    check(shape_contains(&sword, (Point){3, 11}), "the end of the guard is inside");
    check(!shape_contains(&sword, (Point){3, 5}), "left of the blade is outside");
    check(!shape_contains(&sword, (Point){10, 14}), "right of the handle is outside");
    check(!shape_contains(&sword, (Point){6.5, -1}), "above the tip is outside");
    check(shape_contains(&sword, (Point){7.7, 1.5}), "just inside the sloped tip");
    check(!shape_contains(&sword, (Point){7.8, 1.5}), "just outside the sloped tip");

    print_shape(&sword, 13, 16);

    while (sword.count < SHAPE_MAX_POINTS) {
        shape_add(&sword, (Point){0, 0});
    }
    check(!shape_add(&sword, (Point){0, 0}), "a full shape refuses more points");

    // Walking right at these heights goes exactly through corners.
    const Shape diamond = {{{5, 0}, {10, 5}, {5, 10}, {0, 5}}, 4};
    check(!shape_contains(&diamond, (Point){-2, 5}), "outside, passing through two corners");
    check(shape_contains(&diamond, (Point){3, 5}), "inside, passing through one corner");
    check(!shape_contains(&diamond, (Point){0, 0}), "outside, touching the top corner");
    check(!shape_contains(&diamond, (Point){0, 10}), "outside, touching the bottom corner");

    const Shape w = {{
        {0, 0}, {3, 0}, {4.5, 6}, {6.5, 1}, {8.5, 6}, {10, 0}, {13, 0},
        {10, 10}, {8, 10}, {6.5, 6}, {5, 10}, {3, 10},
    }, 12};
    print_shape(&w, 13, 10);
    check(!shape_contains(&w, (Point){6.5, 9}), "between the bottom points of a W is outside");
    check(!shape_contains(&w, (Point){6.5, 10}), "level with the bottom points is outside");
    check(!shape_contains(&w, (Point){4.7, 1}), "in the top left gap is outside");
    check(shape_contains(&w, (Point){3.5, 6}), "in the left leg, passing three corners, is inside");
    return failures == 0 ? 0 : 1;
}
