// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"
#include "run.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

// The picture of a graph whose last node is z, on a canvas of 32. The caller must free it with image_free.
static Image draw(const char *nodes)
{
    static Graph graph;
    char text[1024];
    ReadError error;
    Image image = {0};
    snprintf(text, sizeof(text), "%so = Output z\n", nodes);
    check(graph_read(&graph, text, 0, &error) && graph_run(&graph, graph_output(&graph), &image), "the graph runs");
    return image;
}

static int count_pixels(const char *nodes)
{
    Image image = draw(nodes);
    int count = 0;
    for (int i = 0; i < image.width * image.height; i++) {
        count += image.pixels[i].a > 0;
    }
    image_free(&image);
    return count;
}

static bool is_same(const char *first, const char *second)
{
    Image a = draw(first), b = draw(second);
    const bool same = memcmp(a.pixels, b.pixels, (size_t)a.width * a.height * sizeof(Color)) == 0;
    image_free(&a);
    image_free(&b);
    return same;
}

static void check_repeat(void)
{
    check(is_same("r = Rectangle width 4 height 2\nz = Repeat r columns 3 rows 2 right 6 down 4 shift 2\n",
              "r = Rectangle width 4 height 2\na = Move r right -6 down -2\nb = Move r right 0 down -2\n"
              "c = Move r right 6 down -2\nd = Move r right -4 down 2\ne = Move r right 2 down 2\n"
              "f = Move r right 8 down 2\nz = Combine a b c d e f\n"),
        "copies are in rows, and every second one is shifted");
    const char *dots = "r = Rectangle width 2 height 2\n"
        "z = Repeat r columns 4 rows 4 right 8 down 8 scatter 3 seed %d\n";
    char one[200], two[200];
    snprintf(one, sizeof(one), dots, 1);
    snprintf(two, sizeof(two), dots, 2);
    check(count_pixels(one) == 64 && !is_same(one, two), "scattered copies keep their size, and follow the seed");
    const char *noisy = "r = Rectangle width 8 height 8\nn = Noise r\nz = Repeat n columns 2 right 10 seed %d\n";
    snprintf(one, sizeof(one), noisy, 0);
    snprintf(two, sizeof(two), noisy, 1);
    check(!is_same(one, two) && is_same(one, "r = Rectangle width 8 height 8\nn = Noise r\na = Move n right -5\n"
              "b = Move n right 5\nz = Combine a b\n"), "every copy has its own noise, unless the seed is 0");
    check(count_pixels("a = Rectangle width 1 height 1\nb = Repeat a columns 64 right 1\n"
              "c = Repeat b columns 1 rows 64 down 1\nz = Move c down 24\n") == 512, "too many copies are left out");
}

static void check_ring(void)
{
    check(is_same("r = Rectangle width 2 height 4\nz = Ring r copies 4 distance 8\n",
              "r = Rectangle width 2 height 4\ns = Rectangle width 4 height 2\na = Move r down -8\nb = Move s right 8\n"
              "c = Move r down 8\nd = Move s right -8\nz = Combine a b c d\n") , "copies turn around the middle");
    check(is_same("r = Rectangle width 2 height 4\nx = Axis Point_right 3\n"
              "z = Ring r x copies 4 distance 8 turning Copies_stay_upright\n",
              "r = Rectangle width 2 height 4\na = Move r right 3 down -8\nb = Move r right 11\n"
              "c = Move r right 3 down 8\nd = Move r right -5\nz = Combine a b c d\n"),
        "or stay upright, and go around the point of an axis");
}

int main(void)
{
    check_repeat();
    check_ring();
    return failures == 0 ? 0 : 1;
}
