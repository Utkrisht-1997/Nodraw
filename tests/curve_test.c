// SPDX-License-Identifier: GPL-3.0-or-later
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

// The caller must free the image with image_free.
static Image draw(const char *text)
{
    static Graph graph;
    ReadError error;
    Image image = {0};
    check(graph_read(&graph, text, 0, &error) && graph_run(&graph, graph_output(&graph), &image), "the graph runs");
    return image;
}

static int count_pixels(const Image *image)
{
    int count = 0;
    for (int i = 0; i < image->width * image->height; i++) {
        count += image->pixels[i].a > 0;
    }
    return count;
}

static bool has(const Image *image, int x, int y)
{
    return image_get(image, x, y).a > 0;
}

static void check_lines(void)
{
    Image flat = draw("c = Curve kind Line_with_flat_ends width 4 end_width 4\npoints c -10 0 10 0\n");
    check(count_pixels(&flat) == 80 && has(&flat, 6, 14) && has(&flat, 25, 17) && !has(&flat, 5, 15),
        "a straight line has its width and length");
    image_free(&flat);
    Image round = draw("c = Curve kind Line width 4 end_width 4\npoints c -10 0 10 0\n");
    check(has(&round, 4, 15) && has(&round, 27, 15) && !has(&round, 3, 15) && !has(&round, 4, 13),
        "round ends stick out by half of the width");
    image_free(&round);
    Image narrow = draw("c = Curve kind Line width 8 end_width 0\npoints c -10 0 10 0\n");
    check(has(&narrow, 7, 12) && !has(&narrow, 16, 12) && has(&narrow, 16, 14) && !has(&narrow, 24, 14),
        "it gets narrower towards its end");
    image_free(&narrow);
    Image crossed = draw("c = Curve kind Line smooth 0 width 6 end_width 6\npoints c -10 0 10 0 10 8 0 8 0 -10\n");
    check(has(&crossed, 15, 15) && has(&crossed, 16, 16) && has(&crossed, 17, 15),
        "where it crosses itself is no hole");
    image_free(&crossed);
}

static void check_filled(void)
{
    Image square = draw("c = Curve kind Filled smooth 0\npoints c -8 -8 8 -8 8 8 -8 8\n");
    check(count_pixels(&square) == 256, "without Smooth, all sides are straight");
    image_free(&square);
    Image corners = draw("c = Curve kind Filled\npoints c -8 -8 corner 8 -8 corner 8 8 corner -8 8 corner\n");
    check(count_pixels(&corners) == 256, "the same is true between corners");
    image_free(&corners);
    Image circle = draw("c = Curve kind Filled\npoints c 0 -10 10 0 0 10 -10 0\n");
    check(abs(count_pixels(&circle) - 314) < 12, "four smooth points are a circle");
    image_free(&circle);
    Image ring = draw("c = Curve kind Filled thickness 3\npoints c 0 -10 10 0 0 10 -10 0\n");
    check(!has(&ring, 16, 16) && has(&ring, 16, 7) && has(&ring, 7, 16), "with a thickness, it is a ring");
    image_free(&ring);
}

static void check_files(void)
{
    static Graph graph;
    ReadError error;
    check(graph_read(&graph, "c = Curve\npoints c -8.5 4 0 0 corner 8 4\n", 0, &error)
            && graph.nodes[0].point_count == 3 && graph.nodes[0].points[0].place.x == -8.5
            && graph.nodes[0].points[1].corner && !graph.nodes[0].points[2].corner, "a file has the points");
    char *text = graph_write(&graph, NULL);
    check(text != NULL && strstr(text, "points C -8.5 4 0 0 corner 8 4\n") != NULL, "and they are saved like that");
    free(text);
    check(!graph_read(&graph, "c = Curve\npoints c 1 2\n", 0, &error)
            && !graph_read(&graph, "c = Curve\npoints c 1 2 3\n", 0, &error)
            && !graph_read(&graph, "c = Curve\npoints c 1 2 3 4 round\n", 0, &error)
            && !graph_read(&graph, "c = Ellipse\npoints c 1 2 3 4\n", 0, &error) && error.line == 2,
        "wrong points are refused");
}

int main(void)
{
    check_lines();
    check_filled();
    check_files();
    // All of its points are in the same place.
    Image nothing = draw("c = Curve\npoints c 1 1 1 1 1 1\n");
    check(count_pixels(&nothing) < 20, "a curve without a length is only a dot");
    image_free(&nothing);
    return failures == 0 ? 0 : 1;
}
