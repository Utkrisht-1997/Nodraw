// SPDX-License-Identifier: GPL-3.0-or-later
#include "shade.h"

#include <stdio.h>

static const Light TOP_LEFT = {-1, -1, 1};
static const Surface RIDGE = {SURFACE_RIDGE, 0};
static int failures = 0;

static void check(int actual, int expected, const char *description)
{
    printf("%s: %s has step %d\n", actual == expected ? "ok" : "FAILED", description, actual);
    failures += actual != expected;
}

static int find_step(Surface surface, const Shape *shape, Point point, Light light, int steps)
{
    return shade_step(shade_facing(surface, shape, point), light, steps);
}

int main(void)
{
    const Shape box = {{{0, 0}, {10, 0}, {10, 20}, {0, 20}}, 4};
    const Surface flat = {SURFACE_FLAT, 0};
    check(find_step(RIDGE, &box, (Point){2, 10}, TOP_LEFT, 4), 3, "the left slope");
    check(find_step(RIDGE, &box, (Point){5, 2}, TOP_LEFT, 4), 3, "the top slope");
    check(find_step(RIDGE, &box, (Point){8, 10}, TOP_LEFT, 4), 0, "the right slope");
    check(find_step(RIDGE, &box, (Point){5, 18}, TOP_LEFT, 4), 0, "the bottom slope");
    check(find_step(flat, &box, (Point){5, 10}, TOP_LEFT, 4), 2, "a flat surface");
    check(find_step(RIDGE, &box, (Point){8, 10}, (Light){1, 0, 1}, 4), 3, "the right slope, lit from the right");
    check(find_step(flat, &box, (Point){5, 10}, (Light){0, 0, 1}, 4), 3, "a flat surface, lit from the front");
    check(find_step(RIDGE, &box, (Point){2, 10}, (Light){0, 0, 1}, 4), 2, "a slope, lit from the front");
    check(find_step(flat, &box, (Point){5, 10}, (Light){0, 0, -1}, 4), 0, "a flat surface, lit from behind");
    return failures == 0 ? 0 : 1;
}
