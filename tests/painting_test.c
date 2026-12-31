// SPDX-License-Identifier: GPL-3.0-or-later
#include "painting.h"

#include "animation.h"
#include "read.h"
#include "run.h"
#include "write.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static const Color red = {255, 0, 0, 255}, blue = {0, 0, 255, 255}, none = {0};
static Graph graph, other;

static bool is_color(Color a, Color b)
{
    return memcmp(&a, &b, sizeof(a)) == 0;
}

static void check_drawing(void)
{
    const int first = painting_add(0, 0, 2, 2, (Color[]){red, none, none, none});
    const Painting *painting = painting_get(first);
    check(painting->width == 1 && painting->height == 1, "a painting is only as large as it has to be");
    check(painting_add(-1, -1, 2, 2, (Color[]){none, none, none, red}) == first, "the same one has the same number");
    check(painting_add(0, 0, 1, 1, &none) == 0 && painting_get(0)->width == 0 && painting_get(-5)->width == 0
            && painting_get(1000)->width == 0, "0 and wrong numbers are empty");

    const int second = painting_copy(first);
    check(second != first && painting_draw(second, -3, 4, blue) && painting_get(second)->left == -3
            && painting_get(second)->width == 4 && painting_get(second)->height == 5, "it grows");
    check(is_color(painting_color(painting_get(second), 0, 0), red)
            && is_color(painting_color(painting_get(second), -3, 4), blue) && painting_get(first)->width == 1,
        "the older one stays");
    check(painting_draw(second, 0, 0, none) && painting_get(second)->width == 1 && painting_get(second)->top == 4
            && painting_draw(second, -3, 4, none) && painting_get(second)->width == 0, "and it shrinks to nothing");
    check(!painting_draw(second, 5000, 0, red) && !painting_draw(1000, 0, 0, red), "far away, nothing is possible");
}

static void check_fill(void)
{
    const Color ring[9] = {red, red, red, red, none, red, red, red, red};
    const int number = painting_add(0, 0, 3, 3, ring);
    const Painting *inside = painting_get(painting_fill(number, 1, 1, blue, -4, -4, 4, 4));
    check(is_color(painting_color(inside, 1, 1), blue) && is_color(painting_color(inside, 0, 0), red)
            && inside->width == 3, "a hole can be filled");
    const Painting *outside = painting_get(painting_fill(number, -1, 0, blue, -4, -4, 4, 4));
    check(outside->width == 8 && outside->left == -4 && is_color(painting_color(outside, 1, 1), none)
            && is_color(painting_color(outside, 3, 3), blue), "around it, it goes to the edges");
    check(painting_fill(number, 0, 0, red, -4, -4, 4, 4) == number, "with the same color, nothing changes");
    check(painting_get(painting_fill(number, 0, 0, none, -4, -4, 4, 4))->width == 0, "it can take a color away");
    check(painting_fill(0, 1, 1, red, 0, 0, 4, 4) > 0 && painting_fill(0, 9, 9, red, 0, 0, 4, 4) == -1,
        "an empty one can be filled, but not outside");
}

static void check_depths(void)
{
    static Color pixels[81];
    for (int i = 0; i < 81; i++) {
        pixels[i] = red;
    }
    const Painting *square = painting_get(painting_add(0, 0, 9, 9, pixels));
    check(fabs(painting_depth(square, (Point){4.5, 4.5}) - 3.8) < 0.7 && painting_deepest(square) > 3
            && fabs(painting_depth(square, (Point){1.5, 4.5}) - 1.5) < 0.1
            && painting_depth(square, (Point){9.5, 4.5}) == 0, "it knows how far the edge is");
    pixels[4 * 9 + 4] = none;
    const Painting *ring = painting_get(painting_add(0, 0, 9, 9, pixels));
    check(fabs(painting_depth(ring, (Point){4.5, 3.5}) - 0.7) < 0.4, "a hole has an edge too");
}

static Color pixel_of(Graph *shown, Drawing drawing, int x, int y)
{
    Image image;
    if (!graph_run_as(shown, graph_output(shown), drawing, &image)) {
        return (Color){1, 2, 3, 4};
    }
    const Color color = image.pixels[y * image.width + x];
    image_free(&image);
    return color;
}

static void check_nodes(void)
{
    ReadError error;
    const char *text = "painting 1 -2 -2 3 1 16711680 1 -1 1 255 3 255\n"
                       "p = Paint colors as_painted painting 1\nm = Move p right 1 down 0\n"
                       "o = Output m width 8 height 8\n";
    check(graph_read(&graph, text, 0, &error), "a file can have a painting");
    check(is_color(pixel_of(&graph, DRAW_FINISHED, 3, 2), red) && is_color(pixel_of(&graph, DRAW_FINISHED, 5, 2), blue)
            && is_color(pixel_of(&graph, DRAW_FINISHED, 4, 2), none)
            && is_color(pixel_of(&graph, DRAW_FINISHED, 3, 3), blue), "each pixel is where it was painted, but moved");
    char *written = graph_write(&graph, NULL);
    check(written != NULL && strstr(written, "painting 1 -2 -2 3 1 16711680 1 -1 4 255\n") != NULL
            && graph_read(&other, written, 0, &error) && other.nodes[0].settings[1] == graph.nodes[0].settings[1],
        "it stays the same after saving");
    free(written);
    const char *turned = "painting 1 -2 -2 3 1 16711680 1 -1 1 255 3 255\n"
                         "p = Paint painting 1\nr = Rotate p degrees 90\no = Output r width 8 height 8\n";
    check(graph_read(&graph, turned, 0, &error) && is_color(pixel_of(&graph, DRAW_FINISHED, 5, 2), red)
            && is_color(pixel_of(&graph, DRAW_FINISHED, 5, 4), blue), "it turns with its pixels");
    const char *round = "painting 1 -8 -8 16 256 255\np = Paint painting 1\n"
                        "m = Material p material keep_material surface round\n"
                        "o = Output m width 16 height 16\n";
    check(graph_read(&graph, round, 0, &error) && pixel_of(&graph, DRAW_NORMALS, 0, 8).r < 60
            && pixel_of(&graph, DRAW_NORMALS, 15, 8).r > 195
            && is_color(pixel_of(&graph, DRAW_FINISHED, 0, 8), blue), "a round one keeps its colors");
    const char *wrong[] = {"p = Paint painting 1\n", "painting 2 0 0 1 1 5\n", "painting 1 0 0 2 3 5\n",
        "painting 1 0 0 1 9999 5\n", "painting 1 0 0 1 1\n", "painting 1 0 0 9999 9999 5\n", "painting\n"};
    for (int i = 0; i < 7; i++) {
        check(!graph_read(&other, wrong[i], 0, &error) && error.line == 1, wrong[i]);
    }
}

static void check_keys(void)
{
    ReadError error;
    const char *text = "painting 1 0 0 1 1 16711680\npainting 2 0 0 1 1 255\np = Paint painting 1\n"
                       "keys p painting 1 1 3 2\no = Output p width 8 height 8 frames 4\n";
    check(graph_read(&graph, text, 0, &error) && is_color(pixel_of(&graph, DRAW_FINISHED, 4, 4), red),
        "a painting can have keys");
    animation_show(&graph, animation_timing(&graph), 1);
    check(is_color(pixel_of(&graph, DRAW_FINISHED, 4, 4), red), "it stays until the next key");
    animation_show(&graph, animation_timing(&graph), 2);
    check(is_color(pixel_of(&graph, DRAW_FINISHED, 4, 4), blue), "and then it changes");
    char *written = graph_write(&graph, NULL);
    check(written != NULL && strstr(written, "keys P Painting 1 1 3 2\n") != NULL, "they are written like that too");
    free(written);
}

int main(void)
{
    check_drawing();
    check_fill();
    check_depths();
    check_nodes();
    check_keys();
    return failures == 0 ? 0 : 1;
}
