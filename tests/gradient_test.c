// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"
#include "run.h"

#include <stdio.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

// A flat square of 16 pixels in the middle. The caller must free the image with image_free.
static Image draw(const char *end)
{
    static Graph graph;
    char text[400];
    ReadError error;
    Image image = {0};
    snprintf(text, sizeof(text), "r = Rectangle width 16 height 16\nf = Material r surface Flat\n%s", end);
    check(graph_read(&graph, text, 0, &error)
            && graph_run_as(&graph, graph_output(&graph), DRAW_COLORS, &image), "the graph runs");
    return image;
}

static bool is(const Image *image, int x, int y, int r, int g, int b)
{
    const Color color = image_get(image, x, y);
    return color.r == r && color.g == g && color.b == b && color.a == 255;
}

int main(void)
{
    // From black to white, over a middle that is half of both.
    Image steps = draw("g = Gradient f start 0 end 16777215 steps 4\n");
    check(is(&steps, 8, 8, 0, 0, 0) && is(&steps, 23, 11, 0, 0, 0) && is(&steps, 8, 12, 85, 85, 85)
            && is(&steps, 8, 19, 170, 170, 170) && is(&steps, 8, 20, 255, 255, 255),
        "four equal steps go from the top to the bottom");
    image_free(&steps);

    Image middle = draw("g = Gradient f start 255 middle 65280 end 16711680 steps 3 degrees -90\n");
    check(is(&middle, 8, 8, 0, 0, 255) && is(&middle, 15, 16, 0, 255, 0) && is(&middle, 23, 16, 255, 0, 0),
        "it can have a color in the middle, and go to the right");
    image_free(&middle);

    Image mixed = draw("g = Gradient f start 0 end 16777215 steps 2 edges Checkered\n");
    check(is(&mixed, 8, 13, 0, 0, 0) && is(&mixed, 8, 18, 255, 255, 255)
            && image_get(&mixed, 8, 15).r + image_get(&mixed, 9, 15).r == 255
            && image_get(&mixed, 8, 16).r + image_get(&mixed, 9, 16).r == 255, "checkered edges mix two steps");
    image_free(&mixed);

    Image round = draw("g = Gradient f kind Round start 0 end 16777215 steps 2\n");
    check(is(&round, 16, 16, 0, 0, 0) && is(&round, 9, 16, 255, 255, 255) && is(&round, 16, 9, 255, 255, 255),
        "a round one starts in the middle");
    image_free(&round);

    Image turned = draw("g = Gradient f start 0 end 16777215 steps 4\nt = Rotate g degrees 180\nm = Move t right 5\n");
    check(is(&turned, 13, 23, 0, 0, 0) && is(&turned, 13, 8, 255, 255, 255), "it moves and turns with the object");
    image_free(&turned);

    Image last = draw("g = Gradient f start 0 end 16777215\nc = Colorize g palette Plain color 255\n");
    check(is(&last, 8, 8, 0, 0, 255) && is(&last, 8, 23, 0, 0, 255), "a later color replaces it");
    image_free(&last);
    return failures == 0 ? 0 : 1;
}
