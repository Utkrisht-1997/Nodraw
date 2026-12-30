// SPDX-License-Identifier: GPL-3.0-or-later
#include "part.h"
#include "png.h"
#include "sword.h"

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

static void draw_sword(Image *image, Sword sword, double x, const Palette *palette)
{
    ShadedImage shaded;
    if (!shaded_create(&shaded, image->width, image->height)) {
        failures++;
        return;
    }
    Part parts[SWORD_PARTS];
    sword_parts(sword, parts);
    for (int i = 0; i < SWORD_PARTS; i++) {
        const Shape turned = shape_rotate(parts[i].shape, (Point){0, 0}, 45);
        parts[i].shape = shape_move(turned, x, 16);
        part_shade(&shaded, &parts[i], TOP_LEFT);
    }
    shaded_color(&shaded, palette, image);
    shaded_free(&shaded);
}

int main(void)
{
    ShadedImage wrong;
    check(!shaded_create(&wrong, 0, 8) && !shaded_create(&wrong, 8, IMAGE_MAX_SIZE + 1), "wrong sizes are refused");
    check_box();
    check_shades();

    const int scale = 8;
    Image small, large;
    if (!image_create(&small, 128, 32) || !image_create(&large, 128 * scale, 32 * scale)) {
        return 1;
    }

    const Sword sword = {{26, 5, 4, 0.1}, {11, 2}, {8, 3}, {5}};
    const Sword broadsword = {{24, 9, 6, 0.2}, {17, 3}, {8, 3}, {5}};
    draw_sword(&small, sword, 16, &PALETTE_CLASSIC);
    draw_sword(&small, sword, 48, &PALETTE_FIRE);
    draw_sword(&small, broadsword, 80, &PALETTE_CLASSIC);
    draw_sword(&small, broadsword, 112, &PALETTE_FIRE);

    for (int y = 0; y < large.height; y++) {
        for (int x = 0; x < large.width; x++) {
            image_set(&large, x, y, image_get(&small, x / scale, y / scale));
        }
    }
    check(png_save(&large, OUTPUT_DIR "/colored.png"), "saved " OUTPUT_DIR "/colored.png");
    image_free(&small);
    image_free(&large);
    return failures == 0 ? 0 : 1;
}
