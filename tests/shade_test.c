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
    return failures == 0 ? 0 : 1;
}
