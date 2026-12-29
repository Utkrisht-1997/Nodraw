// SPDX-License-Identifier: GPL-3.0-or-later
#include "outline.h"
#include "png.h"
#include "run.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static bool same_image(const Image *a, const Image *b)
{
    return a->width == b->width && a->height == b->height
        && memcmp(a->pixels, b->pixels, (size_t)a->width * a->height * sizeof(Color)) == 0;
}

static void check_empty_inputs(void)
{
    Graph graph = {0};
    const int shade = graph_add(&graph, NODE_SHADE), palette = graph_add(&graph, NODE_PALETTE);
    const int color = graph_add(&graph, NODE_COLOR), outline = graph_add(&graph, NODE_OUTLINE);
    const int unused = graph_add(&graph, NODE_ROTATE);
    int node = NO_NODE, input = NO_NODE;
    check(graph_find_empty(&graph, outline, &node, &input) && node == outline && input == 0, "its own input is empty");
    graph_connect(&graph, color, outline, 0);
    graph_connect(&graph, shade, color, 0);
    check(graph_find_empty(&graph, outline, &node, &input) && node == color && input == 1, "so is one before it");
    graph_connect(&graph, palette, color, 1);
    check(graph_find_empty(&graph, outline, &node, &input) && node == shade && input == 0, "or one further back");
    check(!graph_find_empty(&graph, palette, &node, &input), "a node without inputs needs nothing");
    check(graph_find_empty(&graph, unused, &node, &input) && node == unused, "an unused node only matters for itself");
    check(!graph_find_empty(&graph, NO_NODE, &node, &input), "a missing node has no inputs");
}

int main(void)
{
    check_empty_inputs();

    // Added back to front, so running them by number would not work.
    Graph graph = {0};
    const int outline = graph_add(&graph, NODE_OUTLINE);
    const int color = graph_add(&graph, NODE_COLOR);
    const int fire_color = graph_add(&graph, NODE_COLOR);
    const int palette = graph_add(&graph, NODE_PALETTE);
    const int fire = graph_add(&graph, NODE_PALETTE);
    const int shade = graph_add(&graph, NODE_SHADE);
    const int rotate = graph_add(&graph, NODE_ROTATE);
    const int assemble = graph_add(&graph, NODE_ASSEMBLE);
    const int blade = graph_add(&graph, NODE_BLADE);
    graph_set(&graph, fire, 0, 1);
    graph_connect(&graph, blade, assemble, 0);
    graph_connect(&graph, graph_add(&graph, NODE_GUARD), assemble, 1);
    graph_connect(&graph, graph_add(&graph, NODE_HANDLE), assemble, 2);
    graph_connect(&graph, assemble, rotate, 0);
    graph_connect(&graph, rotate, shade, 0);
    graph_connect(&graph, shade, color, 0);
    graph_connect(&graph, palette, color, 1);
    graph_connect(&graph, shade, fire_color, 0);
    graph_connect(&graph, fire, fire_color, 1);
    graph_connect(&graph, color, outline, 0);

    Image sword, plain, burning, shorter, none;
    check(!graph_run(&graph, outline, &none), "without a pommel, the sword can't be made");
    graph_connect(&graph, graph_add(&graph, NODE_POMMEL), assemble, 3);
    graph_add(&graph, NODE_ROTATE);
    check(graph_run(&graph, outline, &sword), "a node that isn't needed may be unconnected");
    check(png_save(&sword, OUTPUT_DIR "/graph.png"), "saved " OUTPUT_DIR "/graph.png");

    check(graph_run(&graph, color, &plain), "a node in the middle can be asked for");
    check(plain.width == 32 && !same_image(&plain, &sword), "and has no outline yet");
    check(graph_run(&graph, fire_color, &burning) && !same_image(&burning, &plain),
        "one Shade node can feed two Color nodes");
    check(png_save(&burning, OUTPUT_DIR "/graph_fire.png"), "saved " OUTPUT_DIR "/graph_fire.png");

    Image cleaned;
    check(graph_run(&graph, fire_color, &cleaned) && loose_pixels_remove(&cleaned)
            && same_image(&cleaned, &burning),
        "a sword without an outline has no loose pixels");
    image_free(&cleaned);

    graph_set(&graph, blade, 0, 14);
    check(graph_run(&graph, outline, &shorter) && !same_image(&shorter, &sword), "a setting changes the picture");
    check(!graph_run(&graph, blade, &none), "a blade alone is not an image");
    check(!graph_run(&graph, NO_NODE, &none) && !graph_run(&graph, graph.count, &none), "nor is a missing node");

    image_free(&sword);
    image_free(&plain);
    image_free(&burning);
    image_free(&shorter);
    return failures == 0 ? 0 : 1;
}
