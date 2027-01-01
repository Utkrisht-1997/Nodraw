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

static void check_dots(void)
{
    Graph graph = {0};
    const int star = graph_add(&graph, NODE_POLYGON), combine = graph_add(&graph, NODE_COMBINE);
    const Node *node = &graph.nodes[combine];
    const int most = node_info(NODE_COMBINE)->input_count;
    const double height = box_height(node);
    bool grows = dot_count(node) == 2;
    for (int i = 0; i < most; i++) {
        grows = grows && graph_connect(&graph, star, combine, i) && dot_count(node) == (i + 2 < most ? i + 2 : most);
    }
    check(grows, "Combine has a free dot until it is full");
    check(box_height(node) == height + (most - 2) * ROW_HEIGHT, "its box grows with the dots");

    graph.nodes[combine].inputs[0] = NO_NODE;
    check(dot_count(node) == most, "an empty dot in the middle stays");
    for (int i = 1; i < most; i++) {
        graph.nodes[combine].inputs[i] = NO_NODE;
    }
    check(dot_count(node) == 2, "free dots at the end go away again");
}

static void check_settings(void)
{
    Graph graph = {0};
    const int colorize = graph_add(&graph, NODE_COLORIZE), material = graph_add(&graph, NODE_MATERIAL);
    const Node *colors = &graph.nodes[colorize], *look = &graph.nodes[material];
    bool right = setting_count(colors) == 1 && graph_set(&graph, colorize, 0, 0) && setting_count(colors) == 1;
    check(right && graph_set(&graph, colorize, 0, 2) && setting_count(colors) == COLORIZE_COLORS + RAMP_EDGES + 1
            && graph_set(&graph, colorize, 0, 3)
            && setting_count(colors) == 2,
        "Colorize has shades, a shine and edges with Custom, and one color with Plain");
    const int noise = graph_add(&graph, NODE_NOISE);
    check(setting_count(&graph.nodes[noise]) == 5 && graph_set(&graph, noise, 0, 2)
            && setting_count(&graph.nodes[noise]) == 6, "Noise only has a color for spots");
    static const int counts[] = {2, 2, 2, 3, 3, 7};
    for (int surface = 0; surface < 6; surface++) {
        right = right && graph_set(&graph, material, 1, surface) && setting_count(look) == counts[surface];
    }
    check(right && setting_count(&graph.nodes[graph_add(&graph, NODE_POLYGON)]) == 6,
        "Material only has a size and heights for the surfaces that need them");

    check(graph_set(&graph, material, 0, MATERIAL_CUSTOM) && graph_set(&graph, material, 1, 1)
            && setting_count(look) == MATERIAL_COLORS + RAMP_EDGES + 1 && !setting_is_used(look, 2)
            && !setting_is_used(look, 3)
            && setting_is_showable(look, MATERIAL_COLORS), "a custom material has colors, but a flat one no size");

    const int curve = graph_add(&graph, NODE_CURVE);
    check(graph_set(&graph, curve, 0, 2) && !setting_is_used(&graph.nodes[curve], 3)
            && setting_is_used(&graph.nodes[curve], 5), "a filled curve has a surface, but no width");

    const int axis = graph_add(&graph, NODE_AXIS), rotate = graph_add(&graph, NODE_ROTATE);
    const int mirror = graph_add(&graph, NODE_MIRROR);
    const Node *turned = &graph.nodes[rotate], *mirrored = &graph.nodes[mirror];
    check(setting_count(turned) == 3 && setting_count(mirrored) == 1 && graph_connect(&graph, axis, rotate, 1)
            && graph_connect(&graph, axis, mirror, 1) && setting_count(turned) == 1 && setting_count(mirrored) == 0,
        "an Axis takes the place of the settings it decides");
}

// Group 1 uses ball 0 twice, in two columns of its own. Move 5 uses the group.
static void check_groups(void)
{
    const char *text = "ball = Ellipse\nbox = Group\n  one = Move ball\n  two = Move one\n"
        "  both = Combine two ball\nend\nlast = Move box\nnext = Group\n  other = Ellipse\nend\n";
    Graph graph;
    ReadError error;
    Point places[GRAPH_MAX_NODES];
    const bool read = graph_read(&graph, text, 0, &error);
    layout_nodes(&graph, places);
    const double step = places[1].x - places[0].x;
    check(read && step > BOX_WIDTH && places[5].x == places[1].x + step, "a group takes a single column");
    check(places[2].x == places[0].x && places[3].x == places[2].x + step && places[4].x == places[3].x + step,
        "its contents have columns of their own");
    // Next to Move 5 there is group 6, which nothing uses. It has no dots.
    check(places[0].x == places[6].x && places[6].y == places[0].y + box_height(&graph.nodes[0]) + 32,
        "a group is below what is above it");
    graph_read(&graph, "c = Ellipse\na = Group\nb = Combine c c c\n"
        "m = Material b surface Custom\nshow m size near_edge\nend\nd = Ellipse\ne = Combine a d", 0, &error);
    layout_nodes(&graph, places);
    int node, setting;
    check(find_shown(&graph, 1, 0, &node, &setting) && node == 3 && setting == 2
            && !find_shown(&graph, 1, 1, &node, &setting),
        "a group shows a setting, but not the curve");
    Point picture;
    check(places[4].y == places[1].y + find_height(&graph, 1) + 32 && find_height(&graph, 1) == TITLE_HEIGHT + 82
            && find_picture_place(&graph, 1, &picture) && picture.x >= BOX_WIDTH / 2,
        "its picture is next to its three dots");
    layout_set_pictures(false);
    check(!find_picture_place(&graph, 0, &picture) && box_height(&graph.nodes[0]) == TITLE_HEIGHT + 10,
        "without pictures, boxes are smaller");
    layout_set_pictures(true);
}

int main(void)
{
    const char *sword =
        "blade = Rectangle\nguard = Rectangle\nhandle = Rectangle\npommel = Ellipse\n"
        "sword = Combine blade guard handle pommel\nturned = Rotate sword\nshaded = Shade turned\n"
        "gem = Ellipse\nimage = Combine shaded gem\nfinal = Outline image\n";
    Graph graph;
    ReadError error;
    Point places[GRAPH_MAX_NODES];
    check(graph_read(&graph, sword, 0, &error), "the sword can be read");
    const Point size = layout_nodes(&graph, places);

    bool rightwards = true, apart = true, inside = true;
    for (int i = 0; i < graph.count; i++) {
        const double bottom = places[i].y + box_height(&graph.nodes[i]);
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
    check(places[7].x == places[6].x, "the gem is next to Combine, not at the far left");
    check(places[4].y + box_height(&graph.nodes[4]) / 2 == places[5].y + box_height(&graph.nodes[5]) / 2,
        "columns have their middle at the same height");

    check_dots();
    check_settings();
    check_groups();

    graph.count = 0;
    layout_nodes(&graph, places);
    check(true, "an empty graph works too");
    return failures == 0 ? 0 : 1;
}
