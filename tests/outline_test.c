// SPDX-License-Identifier: GPL-3.0-or-later
#include "outline.h"
#include "png.h"
#include "sword.h"

#include <stdio.h>

static const Color DARK = {24, 20, 37, 255};
static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static bool is_dark(const Image *image, int x, int y)
{
    return image_get(image, x, y).b == DARK.b;
}

static void check_dots(void)
{
    const Color white = {255, 255, 255, 255};
    Image image;
    if (!image_create(&image, 8, 5)) {
        failures++;
        return;
    }
    image_set(&image, 2, 2, white);
    image_set(&image, 3, 2, white);
    image_set(&image, 7, 0, white);
    check(outline_add(&image, DARK), "an outline can be added");

    for (int y = 0; y < image.height; y++) {
        for (int x = 0; x < image.width; x++) {
            printf("%c ", is_dark(&image, x, y) ? 'O' : image_get(&image, x, y).a > 0 ? '#' : '.');
        }
        printf("\n");
    }
    check(is_dark(&image, 1, 2) && is_dark(&image, 4, 2), "left and right get an outline");
    check(is_dark(&image, 2, 1) && is_dark(&image, 2, 3), "above and below get an outline");
    check(!is_dark(&image, 2, 2) && !is_dark(&image, 3, 2), "the art itself is kept");
    check(!is_dark(&image, 1, 1) && !is_dark(&image, 5, 2), "the outline is one pixel thin");
    check(is_dark(&image, 6, 0) && is_dark(&image, 7, 1), "art in the image's corner works");
    image_free(&image);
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
    const Color white = {255, 255, 255, 255};
    Image image;
    if (!image_create(&image, 10, 7)) {
        failures++;
        return;
    }
    for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 10; x++) {
            image_set(&image, x, y, art[y][x] == '#' ? white : (Color){0});
        }
    }
    check(loose_pixels_remove(&image), "loose pixels can be removed");
    check(image_get(&image, 3, 0).a == 0, "a loose tip is removed");
    check(image_get(&image, 6, 1).a > 0, "a sharp tip is kept");
    check(image_get(&image, 9, 1).a > 0, "two touching pixels are kept");
    check(image_get(&image, 1, 5).a > 0, "the middle of a diagonal line is kept");
    image_free(&image);
}

static bool draw_sword(Image *image, Sword sword, const Palette *palette, bool outlined)
{
    Part parts[SWORD_PARTS];
    sword_parts(sword, parts);
    sword_place(parts, (Point){16, 16}, 45);

    ShadedImage shaded;
    if (!shaded_create(&shaded, image->width, image->height)) {
        return false;
    }
    for (int i = 0; i < SWORD_PARTS; i++) {
        part_shade(&shaded, &parts[i], (Light){-1, -1, 1});
    }
    shaded_color(&shaded, palette, image);
    shaded_free(&shaded);
    return !outlined || (loose_pixels_remove(image) && outline_add(image, DARK));
}

int main(void)
{
    check_dots();
    check_loose();

    const Sword sword = {{26, 5, 4, 0.1}, {11, 2}, {8, 3}, {5}};
    const Sword broadsword = {{24, 9, 6, 0.2}, {17, 3}, {8, 3}, {5}};
    const Color grass = {106, 153, 78, 255};
    const int scale = 8;
    Image large;
    if (!image_create(&large, 128 * scale, 32 * scale)) {
        return 1;
    }
    for (int i = 0; i < 4; i++) {
        Image small;
        if (!image_create(&small, 32, 32)) {
            image_free(&large);
            return 1;
        }
        check(draw_sword(&small, i < 2 ? sword : broadsword, &PALETTE_CLASSIC, i % 2 == 1), "drew a sword");
        for (int y = 0; y < large.height; y++) {
            for (int x = 0; x < 32 * scale; x++) {
                const Color color = image_get(&small, x / scale, y / scale);
                image_set(&large, x + i * 32 * scale, y, color.a > 0 ? color : grass);
            }
        }
        image_free(&small);
    }
    check(png_save(&large, OUTPUT_DIR "/outlined.png"), "saved " OUTPUT_DIR "/outlined.png");
    image_free(&large);
    return failures == 0 ? 0 : 1;
}
