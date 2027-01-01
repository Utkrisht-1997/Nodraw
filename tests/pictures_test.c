// SPDX-License-Identifier: GPL-3.0-or-later
// Draws an example and compares it with its saved picture, so that no change makes it different by accident.
#include "png.h"
#include "read.h"
#include "run.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Where the pixels begin in a file from png_save, and what comes before each row. It doesn't compress them.
enum { FIRST_ROW = 43, BEFORE_ROW = 6 };

// Returns NULL if the file can't be read. The caller must free it.
static unsigned char *load(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    unsigned char *data = NULL;
    *size = 0;
    if (file != NULL && fseek(file, 0, SEEK_END) == 0) {
        const long length = ftell(file);
        rewind(file);
        data = length > 0 ? calloc((size_t)length + 1, 1) : NULL;
        *size = data != NULL ? fread(data, 1, (size_t)length, file) : 0;
    }
    if (file != NULL) {
        fclose(file);
    }
    return data;
}

// Draws the finished picture, and next to it those for the light in a game.
// The caller must free the image, but only if this returns true.
static bool draw(const char *text, Image *all)
{
    // Too big for the stack on Windows.
    static Graph graph;
    ReadError error;
    bool made = graph_read(&graph, text, 0, &error);
    *all = (Image){0};
    for (int i = 0; made && i < DRAWING_COUNT; i++) {
        Image image = {0};
        made = graph_run_as(&graph, graph_output(&graph), (Drawing)i, &image)
            && (i > 0 || image_create(all, image.width * DRAWING_COUNT, image.height));
        for (int j = 0; made && j < image.width * image.height; j++) {
            image_set(all, i * image.width + j % image.width, j / image.width, image.pixels[j]);
        }
        image_free(&image);
    }
    if (!made) {
        image_free(all);
    }
    return made;
}

static int count_different(const Image *image, const unsigned char *saved)
{
    int count = 0;
    for (int y = 0; y < image->height; y++) {
        const size_t row = FIRST_ROW + BEFORE_ROW + (size_t)y * (BEFORE_ROW + (size_t)image->width * sizeof(Color));
        for (int x = 0; x < image->width; x++) {
            const Color color = image_get(image, x, y);
            if (memcmp(saved + row + (size_t)x * sizeof(Color), &color, sizeof(Color)) != 0) {
                count++;
                if (count <= 5) {
                    printf("  different at %d, %d\n", x, y);
                }
            }
        }
    }
    return count;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        return 1;
    }
    char example[1000], right[1000], now[1000];
    snprintf(example, sizeof(example), SOURCE_DIR "/examples/%s.txt", argv[1]);
    snprintf(right, sizeof(right), SOURCE_DIR "/tests/pictures/%s.png", argv[1]);
    snprintf(now, sizeof(now), OUTPUT_DIR "/now_%s.png", argv[1]);
    size_t size, right_size, now_size;
    char *text = (char *)load(example, &size);
    Image image;
    if (text == NULL || !draw(text, &image) || !png_save(&image, now)) {
        printf("FAILED: %s can't be drawn\n", argv[1]);
        free(text);
        return 1;
    }
    unsigned char *saved = load(right, &right_size), *made = load(now, &now_size);
    const bool same = saved != NULL && made != NULL && right_size == now_size && memcmp(saved, made, now_size) == 0;
    if (!same) {
        // Byte 16 to 23 are the width and the height.
        const bool same_size = saved != NULL && made != NULL && right_size == now_size
            && memcmp(saved + 16, made + 16, 8) == 0;
        printf("FAILED: %s is different\n", argv[1]);
        if (same_size) {
            printf("  %d pixels\n", count_different(&image, saved));
        } else {
            printf("  there is no saved picture of this size\n");
        }
        printf("If it should be, copy\n  %s\nto\n  %s\n", now, right);
    }
    image_free(&image);
    free(text);
    free(saved);
    free(made);
    return same ? 0 : 1;
}
