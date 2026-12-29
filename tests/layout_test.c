// SPDX-License-Identifier: GPL-3.0-or-later
#include "layout.h"
#include "read.h"

#include <stdio.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

int main(void)
{
    const char *sword =
        "blade = Blade\nguard = Guard\nhandle = Handle\npommel = Pommel\n"
        "sword = Assemble blade guard handle pommel\nturned = Rotate sword\nshaded = Shade turned\n"
        "colors = Palette\nimage = Color shaded colors\nfinal = Outline image\n";
    Graph graph;
    ReadError error;
    Point places[GRAPH_MAX_NODES];
    check(graph_read(&graph, sword, 0, &error), "the sword can be read");
    const Point size = layout_nodes(&graph, places);

    bool rightwards = true, apart = true, inside = true;
    for (int i = 0; i < graph.count; i++) {
        const double bottom = places[i].y + box_height(graph.nodes[i].kind);
        printf("%-9s %4.0f %4.0f\n", node_info(graph.nodes[i].kind)->name, places[i].x, places[i].y);
        inside = inside && places[i].x > 0 && places[i].y > 0 && places[i].x + BOX_WIDTH < size.x && bottom < size.y;
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            const int input = graph.nodes[i].inputs[j];
            rightwards = rightwards && (input == NO_NODE || places[input].x + BOX_WIDTH < places[i].x);
        }
        for (int j = i + 1; j < graph.count; j++) {
            apart = apart && (places[i].x != places[j].x || bottom < places[j].y);
        }
    }
    check(rightwards, "every node is to the right of the nodes it needs");
    check(apart, "no boxes overlap");
    check(inside, "everything is inside the drawing");
    check(places[7].x == places[6].x, "the palette is next to Color, not at the far left");
    check(places[4].y + box_height(NODE_ASSEMBLE) / 2 == places[5].y + box_height(NODE_ROTATE) / 2,
        "columns have their middle at the same height");

    graph.count = 0;
    layout_nodes(&graph, places);
    check(true, "an empty graph works too");
    return failures == 0 ? 0 : 1;
}
