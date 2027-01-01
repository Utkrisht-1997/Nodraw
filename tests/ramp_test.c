// SPDX-License-Identifier: GPL-3.0-or-later
#include "part.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static Ramp make(int darks, int lights)
{
    double settings[RAMP_SETTINGS];
    for (int i = 0; i < RAMP_SETTINGS; i++) {
        settings[i] = -1;
    }
    settings[RAMP_COLOR] = 0x6090B0;
    settings[RAMP_DARKS] = darks;
    settings[RAMP_LIGHTS] = lights;
    return ramp_make(settings);
}

static bool same(Color a, Color b)
{
    return memcmp(&a, &b, sizeof(Color)) == 0;
}

int main(void)
{
    bool seen[RAMP_SETTINGS] = {false}, each = true;
    for (int i = -RAMP_MOST; i <= RAMP_MOST; i++) {
        each = each && ramp_setting(i) >= 0 && ramp_setting(i) < RAMP_SETTINGS && !seen[ramp_setting(i)];
        seen[ramp_setting(i)] = true;
    }
    check(each && !seen[RAMP_SHINE] && !seen[RAMP_DARKS] && !seen[RAMP_LIGHTS], "every shade has its own setting");

    Color shades[PALETTE_SHADES];
    color_shades((Color){0x60, 0x90, 0xB0, 255}, shades);
    const Ramp usual = make(2, 1);
    check(memcmp(usual.colors, shades, sizeof(shades)) == 0, "two dark and one light are the four usual shades");
    bool steps = true, middle = true, gray = true;
    for (int i = 0; i < 100; i++) {
        steps = steps && ramp_step(&usual, (i + 0.5) / 100) == i / 25;
    }
    check(steps && ramp_step(&usual, -0.5) == 0 && ramp_step(&usual, 1) == 3, "and each has a quarter");

    for (int darks = 0; darks <= RAMP_MOST; darks++) {
        for (int lights = 0; lights <= RAMP_MOST; lights++) {
            const Ramp ramp = make(darks, lights);
            // 0.577 is the brightness of what faces the viewer.
            middle = middle && ramp_step(&ramp, 0.577) == darks && same(ramp.colors[darks], shades[2])
                && ramp_step(&ramp, 0) == 0 && ramp_step(&ramp, 1) == darks + lights;
            for (int i = 1; i <= darks + lights; i++) {
                gray = gray && ramp.colors[i].g > ramp.colors[i - 1].g;
            }
        }
    }
    check(middle, "the front always has the color itself, and both ends are used");
    check(gray, "every shade is brighter than the one before");

    Ramp mixed = make(2, 1);
    mixed.mixed = 0.5;
    bool pattern = true;
    for (int i = 0; i < 400; i++) {
        const double brightness = (i + 0.5) / 400, edge = floor(brightness * 4 + 0.5);
        const int a = ramp_mixed_step(&mixed, brightness, 4, 7), b = ramp_mixed_step(&mixed, brightness, 5, 7);
        const bool near = fabs(brightness * 4 - edge) < 0.25 && edge > 0 && edge < 4;
        pattern = pattern && (near ? a == edge - 1 && b == edge : a == b && a == ramp_step(&usual, brightness));
    }
    check(pattern, "half of every shade is a chessboard with the next one");

    ShadedImage shaded;
    Image image;
    Part part = {{{{0, 0}, {4, 0}, {4, 4}, {0, 4}}, 4}, {SURFACE_FLAT, 0}, MATERIAL_GOLD};
    part.ramp = make(0, 0);
    if (shaded_create(&shaded, 4, 4) && image_create(&image, 4, 4)) {
        // Light from behind would make anything else dark.
        part_shade(&shaded, &part, (Light){0, 0, -1});
        shaded_color(&shaded, &PALETTE_CLASSIC, &image);
        check(same(image_get(&image, 1, 1), shades[2]), "a single color never changes");
        part.ramp = make(3, 0);
        part_shade(&shaded, &part, (Light){0, 0, -1});
        shaded_color(&shaded, &PALETTE_CLASSIC, &image);
        check(same(image_get(&image, 1, 1), part.ramp.colors[0]), "but it does with dark shades");
        part.ramp = mixed;
        part.ramp.mixed = 1;
        part_shade(&shaded, &part, (Light){0, -1, 1});
        shaded_color(&shaded, &PALETTE_CLASSIC, &image);
        check(same(image_get(&image, 1, 1), image_get(&image, 2, 1)), "a flat side never becomes one");
        image_free(&image);
    }
    shaded_free(&shaded);
    return failures == 0 ? 0 : 1;
}
