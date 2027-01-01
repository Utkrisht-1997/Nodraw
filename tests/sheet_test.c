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

// Whether every pixel of the finished picture is one of its shades, and the darkest are at the top.
static void check_shades(const char *kind, int shades)
{
    char text[400];
    snprintf(text, sizeof(text), "b = Ellipse width 24 height 24\nm = Material b material Gold\n"
        "n = Noise m amount 0.4\nl = Outline n\no = Output l width 32 height 32 shades %s\n", kind);
    read(text);
    Image image = {0}, all = {0};
    Sheet sheet;
    bool made = sheet_draw(&graph, graph_output(&graph), DRAW_FINISHED, &image, &sheet)
        && sheet_draw_shades(&graph, graph_output(&graph), &all);
    made = made && image.width == 32 && all.width == 32 && all.height == 32 * shades;
    check(made, "all shades are below each other");
    int wrong = 0, darker = 0;
    for (int i = 0; made && i < 32 * 32; i++) {
        bool found = false;
        for (int j = 0; j < shades; j++) {
            found = found || memcmp(&all.pixels[j * 32 * 32 + i], &image.pixels[i], sizeof(Color)) == 0;
        }
        wrong += !found;
        darker += all.pixels[i].r < all.pixels[(shades - 1) * 32 * 32 + i].r;
    }
    check(wrong == 0, "each pixel of the picture is one of them");
    check(darker > 300, "they go from dark to bright");
    image_free(&image);
    image_free(&all);
}

static void check_varied(void)
{
    Image all = {0};
    Sheet sheet;
    Image image = {0};
    read("b = Ellipse width 24 height 24\nm = Colorize b palette Custom color 255 dark_shades 5 light_shades 4\n"
        "s = Rectangle width 30 height 6\nk = Combine s m\nl = Outline k\no = Output l width 32 height 32\n");
    const bool made = sheet_draw(&graph, graph_output(&graph), DRAW_FINISHED, &image, &sheet)
        && sheet_draw_shades(&graph, graph_output(&graph), &all);
    check(made && all.height == 11 * 32, "a ball with ten shades has ten rows, and one that says how many there are");
    int own = 0, usual = 0, wrong = 0;
    for (int i = 0; made && i < 32 * 32; i++) {
        const int counts = all.pixels[10 * 32 * 32 + i].a;
        bool found = image.pixels[i].a == 0;
        for (int j = 0; j < 10; j++) {
            found = found || memcmp(&all.pixels[j * 32 * 32 + i], &image.pixels[i], sizeof(Color)) == 0;
        }
        wrong += !found || (counts == 0) != (image.pixels[i].a == 0);
        own += counts == 255 - 5 * 9 - 4;
        usual += counts == 255 - 2 * 9 - 1;
    }
    check(own > 400 && usual > 50 && wrong == 0, "every pixel knows its own number, and has its color in a row");
    image_free(&all);
    graph.nodes[1].settings[COLORIZE_COLORS + RAMP_EDGES] = 1;
    const bool again = sheet_draw_shades(&graph, graph_output(&graph), &all);
    const int middle = 16 * 32 + 16;
    check(again && all.height == 12 * 32 && all.pixels[11 * 32 * 32 + middle].a == 255 - 82 - 5 * 9 - 4
            && all.pixels[10 * 32 * 32 + middle].a == 255 - 50, "a checkered one has a row with the widths too");
    image_free(&image);
    image_free(&all);
}

int main(void)
{
    check_varied();
    check_shades("Four_levels", 4);
    check_shades("Eight_levels", 8);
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
            && strstr(text, "box_height.png") != NULL && strstr(text, "box_shades.png") != NULL
            && strstr(text, "Animation") == NULL, "it has a scene too");
    char foot[20];
    snprintf(foot, sizeof(foot), "foot = %d\n", sheet.foot);
    check(sheet.foot > 16 && strstr(text, foot) != NULL, "and it knows where the ground is");
    check(sheet_write(&graph, sheet, "box", NULL, 0) == (int)strlen(text), "the length is known before");
    return failures == 0 ? 0 : 1;
}
