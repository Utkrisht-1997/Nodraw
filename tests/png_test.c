// SPDX-License-Identifier: GPL-3.0-or-later
#include "png.h"

#include <stdio.h>

static const char *heart[] = {
    "..KKK....KKK..",
    ".KRRRK..KRRRK.",
    "KRWWRRKKRRRRDK",
    "KRWRRRRRRRRRDK",
    "KRRRRRRRRRRRDK",
    "KRRRRRRRRRRDDK",
    ".KRRRRRRRRDDK.",
    "..KRRRRRRDDK..",
    "...KRRRRDDK...",
    "....KRRDDK....",
    ".....KDDK.....",
    "......KK......",
};

static Color color_of(char letter)
{
    switch (letter) {
    case 'K': return (Color){40, 15, 30, 255};
    case 'R': return (Color){225, 45, 60, 255};
    case 'D': return (Color){150, 25, 60, 255};
    case 'W': return (Color){255, 200, 200, 255};
    default: return (Color){0};
    }
}

int main(void)
{
    const int scale = 16;
    Image picture;
    if (!image_create(&picture, 14 * scale, 12 * scale)) {
        return 1;
    }
    for (int y = 0; y < picture.height; y++) {
        for (int x = 0; x < picture.width; x++) {
            image_set(&picture, x, y, color_of(heart[y / scale][x / scale]));
        }
    }

    const bool saved = png_save(&picture, OUTPUT_DIR "/heart.png");
    printf("%s: saved %s\n", saved ? "ok" : "FAILED", OUTPUT_DIR "/heart.png");

    const bool refused = !png_save(&picture, OUTPUT_DIR "/missing/heart.png");
    printf("%s: a missing folder is reported\n", refused ? "ok" : "FAILED");

    image_free(&picture);
    return saved && refused ? 0 : 1;
}
