// SPDX-License-Identifier: GPL-3.0-or-later
#include "part.h"

#include <stdio.h>

static const Color DARK = {24, 20, 37, 255};
static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static ShadedPixel *pixel_at(const ShadedImage *shaded, int x, int y)
{
    return &shaded->pixels[y * shaded->width + x];
}

static void fill(ShadedImage *shaded, int x, int y)
{
    pixel_at(shaded, x, y)->filled = true;
    shaded_use(shaded, x, y);
}

static bool is_dark(const ShadedImage *shaded, int x, int y)
{
    return pixel_at(shaded, x, y)->line && pixel_at(shaded, x, y)->own[0].b == DARK.b;
}

static void check_dots(void)
{
    ShadedImage image;
    if (!shaded_create(&image, 8, 5)) {
        failures++;
        return;
    }
    fill(&image, 2, 2);
    fill(&image, 3, 2);
    fill(&image, 7, 0);
    check(shaded_outline(&image, DARK), "an outline can be added");

    for (int y = 0; y < image.height; y++) {
        for (int x = 0; x < image.width; x++) {
            printf("%c ", is_dark(&image, x, y) ? 'O' : pixel_at(&image, x, y)->filled ? '#' : '.');
        }
        printf("\n");
    }
    check(is_dark(&image, 1, 2) && is_dark(&image, 4, 2), "left and right get an outline");
    check(is_dark(&image, 2, 1) && is_dark(&image, 2, 3), "above and below get an outline");
    check(!is_dark(&image, 2, 2) && !is_dark(&image, 3, 2), "the art itself is kept");
    check(!is_dark(&image, 1, 1) && !is_dark(&image, 5, 2), "the outline is one pixel thin");
    check(is_dark(&image, 6, 0) && is_dark(&image, 7, 1), "art in the image's corner works");
    shaded_free(&image);
}

static void check_loose(void)
{
    // A blade with a loose tip, a sharp tip, and a thin diagonal line.
    const char *art[] = {
        "...#......",
        "###...#..#",
        "###..###.#",
        "###..###..",
        "#.........",
        ".#........",
        "..#.......",
    };
    ShadedImage image;
    if (!shaded_create(&image, 10, 7)) {
        failures++;
        return;
    }
    for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 10; x++) {
            if (art[y][x] == '#') {
                fill(&image, x, y);
            }
        }
    }
    check(shaded_clean(&image), "loose pixels can be removed");
    check(!pixel_at(&image, 3, 0)->filled, "a loose tip is removed");
    check(pixel_at(&image, 6, 1)->filled, "a sharp tip is kept");
    check(pixel_at(&image, 9, 1)->filled, "two touching pixels are kept");
    check(pixel_at(&image, 1, 5)->filled, "the middle of a diagonal line is kept");
    shaded_free(&image);
}

int main(void)
{
    check_dots();
    check_loose();
    return failures == 0 ? 0 : 1;
}
