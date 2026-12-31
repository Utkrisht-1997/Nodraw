// SPDX-License-Identifier: GPL-3.0-or-later
#include "colors.h"
#include "read.h"
#include "run.h"
#include "write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static Graph graph, other;

static bool has_only(Drawing drawing, int first, int second)
{
    Image image;
    if (!graph_run_as(&graph, graph_output(&graph), drawing, &image)) {
        return false;
    }
    bool only = true;
    for (int i = 0; i < image.width * image.height; i++) {
        const Color pixel = image.pixels[i];
        const int color = pixel.r * 65536 + pixel.g * 256 + pixel.b;
        only = only && (pixel.a == 0 || color == first || color == second);
    }
    image_free(&image);
    return only;
}

static int nearest(int color)
{
    Color pixel = {(uint8_t)(color / 65536), (uint8_t)(color / 256 % 256), (uint8_t)(color % 256), 255};
    Image image = {1, 1, &pixel};
    colors_limit(&graph, &image);
    return pixel.r * 65536 + pixel.g * 256 + pixel.b;
}

int main(void)
{
    check(colors_read(&graph, "ff0000\r\n#00FF00\n\n0000ff\nffff00\nff0000\n"), "a .hex file can be read");
    check(graph.color_count == 4 && graph.colors[1] == 0x00FF00, "each color is there once");
    check(nearest(0xC02010) == 0xFF0000 && nearest(0x3020A0) == 0x0000FF && nearest(0xE0D060) == 0xFFFF00
            && nearest(0x00FF00) == 0x00FF00, "the nearest color is the one that looks most like it");
    char text[100];
    check(colors_write(&graph, text, sizeof(text)) == 28 && strcmp(text, "ff0000\n00ff00\n0000ff\nffff00\n") == 0,
        "and written again");
    check(!colors_read(&graph, "ff00\n") && !colors_read(&graph, "hello\n") && !colors_read(&graph, "")
            && !colors_read(&graph, "ff0000ff\n") && graph.color_count == 4, "a wrong file changes nothing");
    colors_remove(&graph, 1);
    check(graph.color_count == 3 && graph.colors[1] == 0x0000FF && !colors_add(&graph, 0x0000FF), "one can be removed");

    ReadError error;
    check(graph_read(&graph, "r = Rectangle\nl = Outline r\no = Output l\npalette 0 16777215\n", 0, &error)
            && graph.color_count == 2, "a drawing has its own palette");
    check(has_only(DRAW_FINISHED, 0, 0xFFFFFF) && has_only(DRAW_COLORS, 0, 0xFFFFFF), "it has no other colors");
    check(!has_only(DRAW_NORMALS, 0, 0xFFFFFF), "but the pictures for light stay as they are");
    char *written = graph_write(&graph, NULL);
    check(written != NULL && graph_read(&other, written, 0, &error) && other.color_count == 2
            && other.colors[1] == 0xFFFFFF, "it stays the same after saving");
    free(written);
    check(!graph_read(&other, "r = Rectangle\no = Output r\npalette 1 -5\n", 0, &error) && error.line == 3,
        "a color can't be less than 0");

    check(graph_read(&graph, "r = Rectangle\nl = Outline r\no = Output l\ncolors 0 16777215\n", 0, &error)
            && graph.color_count == 2 && !has_only(DRAW_FINISHED, 0, 0xFFFFFF), "some are only there to choose from");
    written = graph_write(&graph, NULL);
    check(written != NULL && graph_read(&other, written, 0, &error) && other.color_count == 2 && other.only_offered,
        "that is saved too");
    free(written);

    Image image = {0};
    graph.color_count = 0;
    check(graph_run(&graph, graph_output(&graph), &image), "without a palette, it runs too");
    colors_collect(&graph, &image);
    check(graph.color_count >= 4 && graph.color_count <= 5, "the colors of a picture can be collected");
    image_free(&image);
    return failures == 0 ? 0 : 1;
}
