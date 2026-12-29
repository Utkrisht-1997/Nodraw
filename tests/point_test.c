// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"
#include "point.h"

#include <math.h>
#include <stdio.h>

static int failures = 0;

// Decimal results can be off by a tiny amount, so exact comparison would fail.
static void check(Point actual, double x, double y, const char *description)
{
    const bool passed = fabs(actual.x - x) < 0.000001 && fabs(actual.y - y) < 0.000001;
    printf("%s: %s gives (%.2f, %.2f)\n", passed ? "ok" : "FAILED", description, actual.x, actual.y);
    failures += !passed;
}

// Positions relative to the centre: blade, guard, then handle.
static const Point sword[] = {
    {0, -5}, {0, -4}, {0, -3}, {0, -2}, {0, -1}, {0, 0},
    {-2, 1}, {-1, 1}, {0, 1}, {1, 1}, {2, 1},
    {0, 2}, {0, 3},
};

static void print_sword(double degrees)
{
    const Point center = {6.5, 6.5};
    Image image;
    if (!image_create(&image, 13, 13)) {
        failures++;
        return;
    }
    for (size_t i = 0; i < sizeof(sword) / sizeof(sword[0]); i++) {
        const Point moved = point_move(sword[i], center.x, center.y);
        const Point turned = point_rotate(moved, center, degrees);
        image_set(&image, (int)floor(turned.x), (int)floor(turned.y), (Color){0, 0, 0, 255});
    }

    printf("\nTurned %.0f degrees\n", degrees);
    for (int y = 0; y < image.height; y++) {
        for (int x = 0; x < image.width; x++) {
            printf("%c ", image_get(&image, x, y).a > 0 ? '#' : '.');
        }
        printf("\n");
    }
    image_free(&image);
}

int main(void)
{
    const Point start = {3, 1};
    const Point origin = {0, 0};
    check(point_move(start, 2, 5), 5, 6, "moving (3, 1) by 2 right and 5 down");
    check(point_rotate(start, origin, 90), -1, 3, "turning (3, 1) by 90 degrees");
    check(point_rotate(start, origin, 45), 1.41421356, 2.82842712, "turning (3, 1) by 45 degrees");
    check(point_rotate(start, (Point){1, 0}, 180), -1, -1, "turning (3, 1) by 180 around (1, 0)");

    print_sword(0);
    print_sword(45);
    print_sword(90);
    return failures == 0 ? 0 : 1;
}
