// SPDX-License-Identifier: GPL-3.0-or-later
#include "part.h"

const Palette PALETTE_CLASSIC = {{
    [MATERIAL_STEEL] = {{62, 68, 98, 255}, {112, 124, 156, 255}, {168, 184, 206, 255}, {232, 240, 248, 255}},
    [MATERIAL_GOLD] = {{122, 66, 36, 255}, {184, 116, 40, 255}, {232, 178, 64, 255}, {255, 232, 140, 255}},
    [MATERIAL_LEATHER] = {{58, 32, 38, 255}, {96, 54, 44, 255}, {138, 84, 56, 255}, {182, 122, 78, 255}},
}};

const Palette PALETTE_FIRE = {{
    [MATERIAL_STEEL] = {{112, 20, 36, 255}, {206, 52, 32, 255}, {250, 132, 38, 255}, {255, 226, 120, 255}},
    [MATERIAL_GOLD] = {{36, 30, 44, 255}, {62, 54, 72, 255}, {96, 88, 108, 255}, {146, 138, 156, 255}},
    [MATERIAL_LEATHER] = {{30, 20, 28, 255}, {58, 34, 40, 255}, {90, 50, 50, 255}, {128, 76, 64, 255}},
}};

void part_draw(Image *image, const Part *part, Light light, const Palette *palette)
{
    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            const Point middle = {x + 0.5, y + 0.5};
            if (shape_contains(&part->shape, middle)) {
                const int step = shade_step(part->surface, &part->shape, middle, light, PALETTE_SHADES);
                image_set(image, x, y, palette->colors[part->material][step]);
            }
        }
    }
}
