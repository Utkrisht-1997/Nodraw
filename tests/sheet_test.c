// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"
#include "run.h"
#include "sheet.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static Graph graph;

static void read(const char *text)
{
    ReadError error;
    check(graph_read(&graph, text, 0, &error), "the graph can be read");
}

int main(void)
{
    // A square that moves two pixels to the right in every frame.
    read("r = Rectangle width 4 height 4\nm = Move r right -4\nkeys m right 1 -4 even 4 2\n"
         "o = Output m width 16 height 16 frames 4 speed 10\n");
    Image image;
    Sheet sheet;
    check(sheet_draw(&graph, graph_output(&graph), DRAW_FINISHED, &image, &sheet) && image.width == 64
            && image.height == 16 && sheet.columns == 4 && sheet.rows == 1, "four frames are next to each other");
    check(sheet.foot == 9, "it stands on its lowest pixel");
    bool right = true;
    for (int i = 0; i < 4; i++) {
        const int left = i * 16 + 2 + i * 2;
        right = right && image_get(&image, left, 8).a > 0 && image_get(&image, left - 1, 8).a == 0
            && image_get(&image, left + 3, 8).a > 0 && image_get(&image, left + 4, 8).a == 0;
    }
    check(right, "each one shows its own moment");
    image_free(&image);

    char text[8192];
    const int length = sheet_write(&graph, sheet, "box", text, sizeof(text));
    check(length == (int)strlen(text) && strstr(text, "path=\"box_color.png\"") != NULL
            && strstr(text, "hframes = 4\nvframes = 1\n") != NULL && strstr(text, "/shades = 4\n") != NULL
            && strstr(text, "length = 0.400\nloop_mode = 1\n") != NULL
            && strstr(text, "Array(0.000, 0.100, 0.200, 0.300)") != NULL && strstr(text, "[0, 1, 2, 3]") != NULL,
        "Godot knows the frames and the speed");

    read("r = Rectangle\no = Output r width 1024 height 8 frames 6 ending Stops_at_the_end shades Eight_levels\n");
    check(sheet_draw(&graph, graph_output(&graph), DRAW_NORMALS, &image, &sheet) && image.width == 4096
            && image.height == 16 && sheet.columns == 4 && sheet.rows == 2 && image_get(&image, 1536, 12).a > 0
            && image_get(&image, 2560, 12).a == 0, "a wide animation has several rows");
    image_free(&image);
    check(sheet_write(&graph, sheet, "box", text, sizeof(text)) > 0 && strstr(text, "loop_mode = 0\n") != NULL
            && strstr(text, "/shades = 8\n") != NULL, "and one that stops doesn't start again");

    read("r = Rectangle\no = Output r\n");
    check(sheet_draw(&graph, graph_output(&graph), DRAW_FINISHED, &image, &sheet) && image.width == 32
            && sheet.columns == 1 && sheet.rows == 1, "a single picture stays as it is");
    image_free(&image);
    check(sheet_write(&graph, sheet, "box", text, sizeof(text)) < (int)sizeof(text)
            && strstr(text, "box_height.png") != NULL && strstr(text, "Animation") == NULL, "it has a scene too");
    char foot[20];
    snprintf(foot, sizeof(foot), "foot = %d\n", sheet.foot);
    check(sheet.foot > 16 && strstr(text, foot) != NULL, "and it knows where the ground is");
    check(sheet_write(&graph, sheet, "box", NULL, 0) == (int)strlen(text), "the length is known before");
    return failures == 0 ? 0 : 1;
}
