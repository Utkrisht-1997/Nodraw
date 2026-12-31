// SPDX-License-Identifier: GPL-3.0-or-later
#include "part.h"

#include <stdio.h>
#include <string.h>

static const Light TOP_LEFT = {-1, -1, 1};
static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static bool has_color(const Image *image, int x, int y, Color expected)
{
    const Color actual = image_get(image, x, y);
    return memcmp(&actual, &expected, sizeof(Color)) == 0;
}

static void check_box(void)
{
    ShadedImage shaded;
    Image image;
    if (!shaded_create(&shaded, 14, 24) || !image_create(&image, 14, 24)) {
        failures++;
        shaded_free(&shaded);
        return;
    }
    const Shape box = {{{2, 2}, {12, 2}, {12, 22}, {2, 22}}, 4};
    const Part part = {box, {SURFACE_RIDGE, 0}, MATERIAL_GOLD};
    part_shade(&shaded, &part, TOP_LEFT);

    shaded_color(&shaded, &PALETTE_CLASSIC, &image);
    check(has_color(&image, 3, 12, (Color){255, 232, 140, 255}), "the lit side is bright gold");
    check(has_color(&image, 10, 12, (Color){122, 66, 36, 255}), "the other side is dark gold");
    check(has_color(&image, 1, 12, (Color){0}), "pixels outside are not changed");

    // This is what a shade brush will do: change the step, not the colour.
    shaded.pixels[12 * shaded.width + 3].step = 0;
    shaded_color(&shaded, &PALETTE_CLASSIC, &image);
    check(has_color(&image, 3, 12, (Color){122, 66, 36, 255}), "a pixel can be shaded by hand");
    shaded_color(&shaded, &PALETTE_FIRE, &image);
    check(has_color(&image, 3, 12, (Color){36, 30, 44, 255}), "it stays dark with another palette");
    check(has_color(&image, 3, 13, (Color){146, 138, 156, 255}), "the pixel below it stays bright");

    shaded_free(&shaded);
    image_free(&image);
}

static int brightness(Color color)
{
    return 3 * color.r + 6 * color.g + color.b;
}

static void check_shades(void)
{
    bool ordered = true;
    Color shades[PALETTE_SHADES];
    for (int i = 0; i < 6 * 6 * 6; i++) {
        const Color color = {(uint8_t)(i % 6 * 51), (uint8_t)(i / 6 % 6 * 51), (uint8_t)(i / 36 * 51), 255};
        color_shades(color, shades);
        for (int j = 1; j < PALETTE_SHADES; j++) {
            ordered = ordered && brightness(shades[j]) >= brightness(shades[j - 1]);
        }
        ordered = ordered && memcmp(&shades[2], &color, sizeof(Color)) == 0;
    }
    check(ordered, "shades of any color go from dark to bright, and one is the color itself");

    ShadedImage shaded;
    Image image;
    if (!shaded_create(&shaded, 4, 4) || !image_create(&image, 4, 4)) {
        failures++;
        shaded_free(&shaded);
        return;
    }
    Part part = {{{{0, 0}, {4, 0}, {4, 4}, {0, 4}}, 4}, {SURFACE_FLAT, 0}, MATERIAL_GOLD};
    color_shades((Color){200, 60, 160, 255}, part.own);
    part_shade(&shaded, &part, TOP_LEFT);
    shaded_color(&shaded, &PALETTE_FIRE, &image);
    check(has_color(&image, 1, 1, (Color){200, 60, 160, 255}), "an own color doesn't follow the palette");
    shaded_free(&shaded);
    image_free(&image);
}

// Counts the colors of a ball, and those that the palette has.
static void count_colors(bool fine, int *all, int *known)
{
    ShadedImage shaded;
    Image image;
    Color found[FINE_SHADES + 1];
    *all = *known = 0;
    if (!shaded_create(&shaded, 32, 32)) {
        return;
    }
    shaded.fine = fine;
    Part part = {{{{0}}, 24}, {SURFACE_ROUND, 15}, MATERIAL_GOLD};
    for (int i = 0; i < 24; i++) {
        part.shape.points[i] = point_rotate((Point){16, 1}, (Point){16, 16}, 15.0 * i);
    }
    part_shade(&shaded, &part, TOP_LEFT);
    if (image_create(&image, 32, 32)) {
        shaded_color(&shaded, &PALETTE_CLASSIC, &image);
        for (int i = 0; i < 32 * 32 && *all <= FINE_SHADES; i++) {
            bool is_new = image.pixels[i].a > 0;
            for (int j = 0; j < *all; j++) {
                is_new = is_new && memcmp(&found[j], &image.pixels[i], sizeof(Color)) != 0;
            }
            for (int j = 0; is_new && j < PALETTE_SHADES; j++) {
                *known += memcmp(&PALETTE_CLASSIC.colors[MATERIAL_GOLD][j], &image.pixels[i], sizeof(Color)) == 0;
            }
            if (is_new) {
                found[(*all)++] = image.pixels[i];
            }
        }
        image_free(&image);
    }
    shaded_free(&shaded);
}

int main(void)
{
    ShadedImage wrong;
    check(!shaded_create(&wrong, 0, 8) && !shaded_create(&wrong, 8, IMAGE_MAX_SIZE + 1), "wrong sizes are refused");
    check_box();
    check_shades();
    int all, known;
    count_colors(false, &all, &known);
    check(all == 4 && known == 4, "a ball has the four shades of its material");
    count_colors(true, &all, &known);
    check(all == 8 && known == 4, "a fine one has these and four more in between");
    return failures == 0 ? 0 : 1;
}
