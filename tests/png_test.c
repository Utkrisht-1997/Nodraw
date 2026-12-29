// SPDX-License-Identifier: GPL-3.0-or-later
#include "png.h"

#include <stdio.h>
#include <string.h>

// A 1x1 gold image, made separately with Python instead of our own code.
static const uint8_t expected[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,  // signature
    0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,  // length 13, "IHDR"
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,  // width 1, height 1
    0x08, 0x06, 0x00, 0x00, 0x00,                    // 8 bits, red green blue alpha
    0x1F, 0x15, 0xC4, 0x89,                          // checksum
    0x00, 0x00, 0x00, 0x10, 0x49, 0x44, 0x41, 0x54,  // length 16, "IDAT"
    0x78, 0x01,                                      // compression format
    0x01, 0x05, 0x00, 0xFA, 0xFF,                    // last block, size 5, flipped size
    0x00, 0xFF, 0xC8, 0x00, 0xFF,                    // filter 0, gold pixel
    0x07, 0x58, 0x02, 0xC7,                          // pixel checksum
    0xCE, 0x27, 0x05, 0xE3,                          // checksum
    0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44,  // length 0, "IEND"
    0xAE, 0x42, 0x60, 0x82,                          // checksum
};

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

static bool writes_expected_bytes(void)
{
    const char *path = OUTPUT_DIR "/pixel.png";
    Image pixel;
    if (!image_create(&pixel, 1, 1)) {
        return false;
    }
    image_set(&pixel, 0, 0, (Color){255, 200, 0, 255});
    const bool saved = png_save(&pixel, path);
    image_free(&pixel);

    FILE *file = saved ? fopen(path, "rb") : NULL;
    if (file == NULL) {
        return false;
    }
    // One byte of extra room, so a file that is too long is noticed.
    uint8_t actual[sizeof(expected) + 1];
    const size_t size = fread(actual, 1, sizeof(actual), file);
    fclose(file);
    return size == sizeof(expected) && memcmp(actual, expected, size) == 0;
}

int main(void)
{
    const bool exact = writes_expected_bytes();
    printf("%s: a 1x1 PNG has exactly the right bytes\n", exact ? "ok" : "FAILED");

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
    return exact && saved && refused ? 0 : 1;
}
