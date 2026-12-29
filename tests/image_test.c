// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"

#include <stdio.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    if (!passed) {
        failures++;
    }
}

static void print_image(const Image *image)
{
    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            printf("%c ", image_get(image, x, y).a > 0 ? '#' : '.');
        }
        printf("\n");
    }
}

int main(void)
{
    const Color gold = {255, 200, 0, 255};
    Image image;

    check(!image_create(&image, 0, 5), "a width of 0 is refused");
    check(!image_create(&image, 5, IMAGE_MAX_SIZE + 1), "a huge height is refused");

    if (!image_create(&image, 7, 5)) {
        printf("FAILED: could not create the image\n");
        return 1;
    }
    check(image_get(&image, 3, 2).a == 0, "a new image is transparent");

    for (int x = 1; x <= 5; x++) {
        image_set(&image, x, 2, gold);
    }
    for (int y = 0; y < image.height; y++) {
        image_set(&image, 3, y, gold);
    }
    print_image(&image);

    check(image_get(&image, 3, 4).g == 200, "a pixel keeps its colour");
    check(image_get(&image, 0, 0).a == 0, "other pixels are unchanged");

    image_set(&image, 7, 0, gold);
    check(image_get(&image, 0, 1).a == 0, "drawing past the right edge does nothing");
    check(image_get(&image, -1, 2).a == 0, "outside the image is transparent");

    image_free(&image);
    check(image.pixels == NULL, "a freed image is empty");
    return failures == 0 ? 0 : 1;
}
