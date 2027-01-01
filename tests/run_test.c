// SPDX-License-Identifier: GPL-3.0-or-later
#include "png.h"
#include "read.h"
#include "run.h"
#include "sign.h"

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

#define SWORD_PARTS 4

// Adds a guard with three parts attached to it, and connects them. Returns the first of the four.
static int add_sword(Graph *graph, int combine)
{
    static const double sizes[SWORD_PARTS][2] = {{11, 2}, {5, 16}, {3, 8}, {5, 5}};
    static const Attachment places[SWORD_PARTS] = {{0}, {SIDE_ABOVE, 0, 0}, {SIDE_BELOW, 0, 0}, {SIDE_BELOW, 2, 0}};
    const int first = graph->count;
    for (int i = 0; i < SWORD_PARTS; i++) {
        const int part = graph_add(graph, i < 3 ? NODE_RECTANGLE : NODE_ELLIPSE);
        graph_set(graph, part, 0, sizes[i][0]);
        graph_set(graph, part, 1, sizes[i][1]);
        graph_connect(graph, part, combine, i);
        graph_attach(graph, combine, i, places[i]);
    }
    return first;
}

static int count_pixels(const Image *image)
{
    int count = 0;
    for (int i = 0; i < image->width * image->height; i++) {
        count += image->pixels[i].a != 0;
    }
    return count;
}

// Counts filled pixels that touch the rest at one corner or not at all.
static int count_loose(const Image *image)
{
    int loose = 0;
    for (int i = 0; i < image->width * image->height; i++) {
        int near = 0;
        for (int j = 0; j < 9; j++) {
            const int right = j % 3 - 1, down = j / 3 - 1;
            const bool filled = image_get(image, i % image->width + right, i / image->width + down).a > 0;
            // A side counts more than any single corner.
            near += !filled || j == 4 ? 0 : right == 0 || down == 0 ? 2 : 1;
        }
        loose += image->pixels[i].a > 0 && near <= 1;
    }
    return loose;
}

// Combines every choice of three shapes next to each other, and prints how many pixels each has.
static void check_missing_shapes(void)
{
    static Graph graph;
    const int combine = graph_add(&graph, NODE_COMBINE), shade = graph_add(&graph, NODE_SHADE);
    const int classic_color = graph_add(&graph, NODE_COLORIZE), output = graph_add(&graph, NODE_OUTPUT);
    graph_set(&graph, classic_color, 0, 0);
    // Three shapes next to each other are wider than the usual canvas.
    graph_set(&graph, output, 0, 64);
    graph_connect(&graph, combine, shade, 0);
    graph_connect(&graph, shade, output, 0);
    enum { SHAPES = 3 };
    int moves[SHAPES], pixels[1 << SHAPES] = {0};
    for (int i = 0; i < SHAPES; i++) {
        const int shape = graph_add(&graph, (NodeKind)(NODE_RECTANGLE + i));
        moves[i] = graph_add(&graph, NODE_MOVE);
        graph_connect(&graph, shape, moves[i], 0);
        graph_set(&graph, moves[i], 0, 18 * i - 18);
    }
    bool ran = true, smaller = true;
    Image image, classic;
    for (int choice = 0; choice < 1 << SHAPES; choice++) {
        for (int i = 0; i < SHAPES; i++) {
            graph.nodes[combine].inputs[i] = choice >> i & 1 ? moves[i] : NO_NODE;
        }
        ran = graph_run(&graph, output, &image) && ran;
        pixels[choice] = count_pixels(&image);
        image_free(&image);
        printf("%d ", pixels[choice]);
        for (int i = 0; i < SHAPES; i++) {
            smaller = smaller && (!(choice >> i & 1) || pixels[choice] > pixels[choice & ~(1 << i)]);
        }
    }
    check(ran && smaller, "every shape can be left out, and is then missing in the picture");
    check(pixels[0] == 0, "without any shapes, the picture is empty");

    check(graph_run(&graph, output, &image) && graph_connect(&graph, shade, classic_color, 0)
            && graph_connect(&graph, classic_color, output, 0)
            && graph_run(&graph, output, &classic) && same_image(&image, &classic),
        "without Colorize, the colors are the classic ones");
    image_free(&image);
    image_free(&classic);
}

// Returns the picture of an output connected to this node.
static Image picture_of(Graph *graph, int source, int output)
{
    Image image = {0};
    check(graph_connect(graph, source, output, 0) && graph_run(graph, output, &image), "it can be shown");
    return image;
}

static void check_left_out_nodes(void)
{
    static Graph graph;
    const int star = graph_add(&graph, NODE_POLYGON), combine = graph_add(&graph, NODE_COMBINE);
    const int shade = graph_add(&graph, NODE_SHADE), color = graph_add(&graph, NODE_COLORIZE);
    const int short_color = graph_add(&graph, NODE_COLORIZE), output = graph_add(&graph, NODE_OUTPUT);
    graph_connect(&graph, star, combine, 0);
    graph_connect(&graph, combine, shade, 0);
    graph_connect(&graph, shade, color, 0);
    graph_set(&graph, color, 0, 0);
    graph_set(&graph, short_color, 0, 0);
    check(graph_connect(&graph, combine, short_color, 0), "Colorize takes an object without Shade");

    Image complete = picture_of(&graph, color, output);
    const int sources[] = {short_color, shade, combine};
    const char *const names[] = {"without Shade", "without Colorize", "without both"};
    for (int i = 0; i < 3; i++) {
        Image image = picture_of(&graph, sources[i], output);
        check(count_pixels(&image) > 0 && same_image(&image, &complete), names[i]);
        image_free(&image);
    }
    image_free(&complete);
    check(!graph_connect(&graph, output, shade, 0), "an image can't become an object again");
}

// A shape connected directly must look the same as one that goes through Combine.
static void check_single_parts(void)
{
    const NodeKind users[] = {NODE_ROTATE, NODE_SHADE, NODE_COLORIZE, NODE_OUTPUT};
    for (int i = 0; i < 4; i++) {
        Graph graph = {0};
        const int star = graph_add(&graph, NODE_POLYGON), combine = graph_add(&graph, NODE_COMBINE);
        const int user = graph_add(&graph, users[i]), output = graph_add(&graph, NODE_OUTPUT);
        graph_connect(&graph, star, combine, 0);
        graph_connect(&graph, combine, user, 0);
        Image combined = picture_of(&graph, user, output);
        check(graph_connect(&graph, star, user, 0), node_info(users[i])->name);
        Image single = picture_of(&graph, user, output);
        check(count_pixels(&single) > 0 && same_image(&single, &combined), "takes a single shape");
        image_free(&combined);
        image_free(&single);
    }
}

static void check_empty_inputs(void)
{
    static Graph graph;
    const int shade = graph_add(&graph, NODE_SHADE), star = graph_add(&graph, NODE_POLYGON);
    const int color = graph_add(&graph, NODE_COLORIZE), outline = graph_add(&graph, NODE_OUTLINE);
    const int unused = graph_add(&graph, NODE_ROTATE);
    int node = NO_NODE, input = NO_NODE;
    check(graph_find_empty(&graph, outline, &node, &input) && node == outline && input == 0, "its own input is empty");
    graph_connect(&graph, color, outline, 0);
    check(graph_find_empty(&graph, outline, &node, &input) && node == color && input == 0, "so is one before it");
    graph_connect(&graph, shade, color, 0);
    check(graph_find_empty(&graph, outline, &node, &input) && node == shade && input == 0, "or one further back");
    check(!graph_find_empty(&graph, star, &node, &input), "a node without inputs needs nothing");
    check(graph_find_empty(&graph, unused, &node, &input) && node == unused, "an unused node only matters for itself");
    check(!graph_find_empty(&graph, NO_NODE, &node, &input), "a missing node has no inputs");
}

static void check_one_node(void)
{
    static Graph graph;
    Image one = {0};
    const int shape = graph_add(&graph, NODE_ELLIPSE), turned = graph_add(&graph, NODE_ROTATE);
    const int axis = graph_add(&graph, NODE_AXIS), output = graph_add(&graph, NODE_OUTPUT);
    Image alone = picture_of(&graph, shape, output);
    check(graph_run_node(&graph, turned, &one) && count_pixels(&one) == 0, "a node with an empty input shows nothing");
    image_free(&one);
    check(graph_run_node(&graph, axis, &one) && count_pixels(&one) == 0, "neither does an axis");
    image_free(&one);
    graph_connect(&graph, shape, turned, 0);
    graph_connect(&graph, turned, output, 0);
    check(graph_run_node(&graph, shape, &one) && same_image(&one, &alone), "a node shows only what it gives");
    image_free(&one);
    image_free(&alone);
}

// All of them at once must be the same as one after the other.
static void check_every_node(void)
{
    const char *text = "ball = Ellipse\nbox = Group\n  round = Material ball surface Round\nend\n"
        "hat = Rectangle\nhide hat\nboth = Combine box hat\nlines = Outline both\n"
        "axis = Axis\nturned = Rotate ball axis\no = Output lines width 20\n";
    static Graph graph;
    static Image every[GRAPH_MAX_NODES];
    ReadError error;
    bool same = graph_read(&graph, text, 0, &error);
    // The first one has an empty input, so the second one has nothing to move.
    const int empty = graph_add(&graph, NODE_ROTATE), after = graph_add(&graph, NODE_MOVE);
    same = same && graph_connect(&graph, empty, after, 0) && graph_run_every(&graph, NULL, every);
    int drawn = 0;
    for (int i = 0; i < graph.count; i++) {
        Image one = {0};
        same = same && graph_run_node(&graph, i, &one);
        same = same && (every[i].pixels != NULL ? same_image(&one, &every[i])
                : graph.nodes[i].kind == NODE_GROUP || count_pixels(&one) == 0);
        drawn += every[i].pixels != NULL;
        image_free(&one);
        image_free(&every[i]);
    }
    check(same && drawn == 7, "all nodes at once give the same as each one alone");
}

// Only the nodes after a change get another number, and only those that are wanted are drawn.
static void check_signs(void)
{
    static Graph graph;
    static Image every[GRAPH_MAX_NODES];
    uint64_t before[GRAPH_MAX_NODES], after[GRAPH_MAX_NODES];
    ReadError error;
    bool right = graph_read(&graph, "a = Ellipse\nb = Rectangle\nm = Move a\nc = Combine m b\n"
                                    "o = Output c\n", 0, &error)
        && graph_sign(&graph, before) && graph_sign(&graph, after) && memcmp(before, after, 5 * sizeof(before[0])) == 0;
    check(right && before[0] != before[1], "the same graph has the same signs");
    graph_set(&graph, 2, 0, 3);
    right = graph_sign(&graph, after);
    for (int i = 0; i < 5; i++) {
        right = right && (before[i] == after[i]) == (i < 2);
    }
    check(right, "a change is seen in everything after it");
    graph.nodes[3].hidden_inputs[1] = true;
    graph_sign(&graph, before);
    check(before[2] == after[2] && before[3] != after[3], "a closed eye is a change");
    graph_set(&graph, 4, 0, 48);
    graph_sign(&graph, after);
    check(before[0] != after[0], "another size changes all of them");

    bool wanted[GRAPH_MAX_NODES] = {[3] = true};
    Image one = {0};
    right = graph_run_every(&graph, wanted, every) && graph_run_node(&graph, 3, &one) && same_image(&one, &every[3]);
    check(right && every[0].pixels == NULL && every[4].pixels == NULL, "only the wanted node is drawn");
    image_free(&one);
    image_free(&every[3]);
}

static void check_all_layers(void)
{
    static Graph graph;
    Image all = {0}, alone = {0}, small = {0};
    check(graph_run_all(&graph, &all) && all.width == 32 && count_pixels(&all) == 0,
        "an empty graph is an empty picture");
    image_free(&all);

    const int large = graph_add(&graph, NODE_ELLIPSE), output = graph_add(&graph, NODE_OUTPUT);
    alone = picture_of(&graph, large, output);
    graph_add(&graph, NODE_ROTATE);
    check(graph_run_all(&graph, &all) && same_image(&all, &alone), "an unconnected Rotate doesn't show");
    image_free(&all);

    const int little = graph_add(&graph, NODE_RECTANGLE);
    graph_set(&graph, little, 0, 4);
    graph_set(&graph, little, 1, 4);
    small = picture_of(&graph, little, output);
    graph_connect(&graph, large, output, 0);
    bool front = graph_run_all(&graph, &all) && !same_image(&all, &alone);
    for (int i = 0; front && i < 32 * 32; i++) {
        const Color *expected = small.pixels[i].a > 0 ? &small.pixels[i] : &alone.pixels[i];
        front = memcmp(&all.pixels[i], expected, sizeof(Color)) == 0;
    }
    check(front, "an unconnected shape is in front of the older one");
    image_free(&all);

    graph.nodes[little].hidden = true;
    check(graph_run_all(&graph, &all) && same_image(&all, &alone), "a hidden shape doesn't show");
    image_free(&all);
    graph.nodes[little].hidden = false;
    graph.nodes[large].hidden = true;
    check(graph_run_all(&graph, &all) && same_image(&all, &small), "nor does a result that needs a hidden shape");
    image_free(&all);
    graph.nodes[large].hidden = false;

    // Wider than the usual canvas, so it would be cut off there.
    graph_set(&graph, little, 0, 60);
    graph_set(&graph, output, 0, 64);
    check(graph_run_all(&graph, &all) && all.width == 64 && all.height == 32 && image_get(&all, 1, 16).a == 0
            && image_get(&all, 2, 16).a > 0 && image_get(&all, 61, 16).a > 0,
        "an unconnected shape gets the canvas of Output");
    image_free(&all);
    graph_connect(&graph, graph_add(&graph, NODE_SHADE), output, 0);
    graph_connect(&graph, little, graph.count - 1, 0);
    graph_set(&graph, output, 0, 16);
    graph_set(&graph, output, 1, 16);
    check(graph_run(&graph, output, &all) && all.width == 16 && all.height == 16 && image_get(&all, 0, 8).a > 0,
        "and so does a Shade node, which cuts off the rest");
    image_free(&all);
    image_free(&alone);
    image_free(&small);
}

// Hides one node of the start sword after another.
static void check_hidden_parts(void)
{
    static Graph sword;
    const int combine = graph_add(&sword, NODE_COMBINE), rotate = graph_add(&sword, NODE_ROTATE);
    const int shade = graph_add(&sword, NODE_SHADE), result = graph_add(&sword, NODE_OUTPUT);
    graph_connect(&sword, combine, rotate, 0);
    graph_connect(&sword, rotate, shade, 0);
    graph_connect(&sword, shade, result, 0);
    const int first = add_sword(&sword, combine);
    for (int i = 1; i < SWORD_PARTS; i++) {
        // Without a gap, turned parts overlap, and hiding one shows what is behind it.
        sword.nodes[combine].attached[i].distance = 1;
    }
    Layer layers[8];
    bool found = graph_layers(&sword, layers, 8) == SWORD_PARTS && graph_layers(&sword, layers, 3) == 3;
    for (int i = 0; i < 3; i++) {
        found = found && layers[i].result == result && layers[i].node == first + i;
    }
    check(found, "a sword has four layers");

    Image whole, all;
    int missing = 0;
    bool in_place = graph_run(&sword, result, &whole);
    for (int i = 0; in_place && i < sword.count; i++) {
        sword.nodes[i].hidden = true;
        in_place = graph_run_all(&sword, &all);
        int gone = 0;
        for (int j = 0; in_place && j < 32 * 32; j++) {
            gone += whole.pixels[j].a > 0 && all.pixels[j].a == 0;
            in_place = all.pixels[j].a == 0 || memcmp(&all.pixels[j], &whole.pixels[j], sizeof(Color)) == 0;
        }
        in_place = in_place && (i <= result ? gone == count_pixels(&whole) : gone > 0);
        missing += i > result ? gone : 0;
        Image output = {0};
        in_place = in_place && graph_run(&sword, result, &output) && same_image(&output, &all);
        image_free(&output);
        // A hidden part and its own layer give the whole sword together.
        if (in_place && i > result) {
            const int left = count_pixels(&all);
            sword.nodes[i].hidden = false;
            in_place = graph_run_layer(&sword, (Layer){i, result}, &output) && count_pixels(&output) == gone
                && left + gone == count_pixels(&whole);
            for (int j = 0; in_place && j < 32 * 32; j++) {
                in_place = output.pixels[j].a == 0 || memcmp(&output.pixels[j], &whole.pixels[j], sizeof(Color)) == 0;
            }
            image_free(&output);
            sword.nodes[i].hidden = true;
            in_place = in_place && graph_layers(&sword, layers, 8) == SWORD_PARTS - 1;
        }
        image_free(&all);
        sword.nodes[i].hidden = false;
    }
    printf("The sword has %d pixels, and its hidden parts had %d\n", count_pixels(&whole), missing);
    check(in_place && missing == count_pixels(&whole), "hiding a part leaves every other pixel as it was");
    image_free(&whole);
}

// Combined objects must look exactly like the same objects in the view of all layers.
static void check_combine(void)
{
    static Graph graph;
    int swords[2];
    for (int i = 0; i < 2; i++) {
        const int combine = graph_add(&graph, NODE_COMBINE), rotate = graph_add(&graph, NODE_ROTATE);
        add_sword(&graph, combine);
        graph_connect(&graph, combine, rotate, 0);
        swords[i] = rotate;
    }
    const int star = graph_add(&graph, NODE_POLYGON), move = graph_add(&graph, NODE_MOVE);
    graph_set(&graph, star, 0, 11);
    graph_connect(&graph, star, move, 0);
    bool same = true;
    for (int i = 0; i < 40; i++) {
        graph_set(&graph, swords[0], 0, i * 9);
        graph_set(&graph, swords[1], 0, i * 17 + -340);
        graph_set(&graph, move, 0, i % 7 * 1.3 - 4);
        graph_set(&graph, move, 1, i % 5 * 2.6 - 5);
        // Without this node, the two swords and the star are three results.
        Graph combined = graph;
        const int combine = graph_add(&combined, NODE_COMBINE), again = graph_add(&combined, NODE_COMBINE);
        graph_connect(&combined, swords[0], combine, 1);
        graph_connect(&combined, swords[1], combine, 3);
        graph_connect(&combined, combine, again, 0);
        graph_connect(&combined, move, again, 1);
        Image all = {0}, one = {0};
        same = same && graph_run_all(&graph, &all) && graph_run_all(&combined, &one) && same_image(&all, &one);
        image_free(&all);
        image_free(&one);
    }
    check(same, "Combine keeps every object as it is");
}

// Two balls, and a hat that is attached to the first one, are combined with a third ball.
static void check_nested_groups(void)
{
    const double right[] = {-9.4, 0, 9.5}, down[] = {0.4, 0, 0.5};
    Image images[2] = {0};
    for (int first = 0; first < 2; first++) {
        Graph graph = {0};
        const int inner = graph_add(&graph, NODE_COMBINE), outer = graph_add(&graph, NODE_COMBINE);
        for (int i = 0; i < 3; i++) {
            const int ball = graph_add(&graph, NODE_ELLIPSE), move = graph_add(&graph, NODE_MOVE);
            graph_set(&graph, ball, 0, 6 + i);
            graph_set(&graph, ball, 1, 6 + i);
            graph_set(&graph, move, 0, right[i]);
            graph_set(&graph, move, 1, down[i]);
            graph_connect(&graph, ball, move, 0);
            graph_connect(&graph, move, i == 0 ? outer : inner, i == 0 ? first : i - 1);
        }
        const int hat = graph_add(&graph, NODE_RECTANGLE);
        graph_set(&graph, hat, 0, 11);
        graph_set(&graph, hat, 1, 2);
        graph_connect(&graph, hat, inner, 2);
        graph_attach(&graph, inner, 2, (Attachment){SIDE_ABOVE, 0, 0});
        graph_connect(&graph, inner, outer, 1 - first);
        images[first] = picture_of(&graph, outer, graph_add(&graph, NODE_OUTPUT));
    }
    // Nothing touches, so the order of the outer Combine must not matter.
    check(same_image(&images[0], &images[1]), "a Combine in another one keeps its groups apart");
    image_free(&images[0]);
    image_free(&images[1]);
}

// The same star is combined twice, and one of the two is hidden.
static int add_square(Graph *graph, double size)
{
    const int square = graph_add(graph, NODE_RECTANGLE);
    graph_set(graph, square, 0, size);
    graph_set(graph, square, 1, size);
    return square;
}

static void check_pixels(Graph *graph, int source, int output, int expected, const char *description)
{
    Image image = picture_of(graph, source, output);
    printf("%d pixels: ", count_pixels(&image));
    check(count_pixels(&image) == expected, description);
    image_free(&image);
}

static void check_cut(void)
{
    static Graph graph;
    const int block = add_square(&graph, 20), hole = add_square(&graph, 8), core = add_square(&graph, 4);
    const int move = graph_add(&graph, NODE_MOVE), scale = graph_add(&graph, NODE_SCALE);
    const int cut = graph_add(&graph, NODE_CUT), ring = graph_add(&graph, NODE_CUT);
    const int combine = graph_add(&graph, NODE_COMBINE), output = graph_add(&graph, NODE_OUTPUT);
    graph_connect(&graph, block, cut, 0);
    check_pixels(&graph, cut, output, 400, "without a cutter, everything stays");
    graph_connect(&graph, hole, cut, 1);
    check_pixels(&graph, cut, output, 400 - 64, "a hole in the middle");
    graph.nodes[hole].hidden = true;
    check_pixels(&graph, cut, output, 400, "a hidden cutter doesn't cut");
    graph.nodes[hole].hidden = false;

    graph_set(&graph, scale, 0, 50);
    graph_connect(&graph, cut, scale, 0);
    check_pixels(&graph, scale, output, 100 - 16, "the hole changes its size with the object");
    graph_connect(&graph, block, combine, 0);
    graph_connect(&graph, cut, combine, 1);
    check_pixels(&graph, combine, output, 400, "what is behind the hole can be seen");

    graph_set(&graph, move, 0, 10);
    graph_connect(&graph, hole, move, 0);
    graph_connect(&graph, move, cut, 1);
    check_pixels(&graph, cut, output, 400 - 32, "a bite out of the right side");
    Layer layers[4];
    const int count = graph_layers(&graph, layers, 4);
    int blocks = 0, cutters = 0;
    for (int i = 0; i < count; i++) {
        Image one = {0};
        const bool cut_block = layers[i].node == block && layers[i].result == output;
        blocks += cut_block && graph_run_layer(&graph, layers[i], &one) && count_pixels(&one) == 400 - 32;
        cutters += layers[i].node == hole;
        image_free(&one);
    }
    check(blocks == 1 && cutters == 0, "a layer has its hole, and the cutter is not a layer");
    graph_connect(&graph, hole, ring, 0);
    graph_connect(&graph, core, ring, 1);
    graph_connect(&graph, ring, cut, 1);
    check_pixels(&graph, cut, output, 400 - 64 + 16, "something with a hole can cut too");
}

static bool same_pixels(const Image *image, int x1, int y1, int x2, int y2)
{
    const Color a = image->pixels[y1 * image->width + x1], b = image->pixels[y2 * image->width + x2];
    return a.a > 0 && memcmp(&a, &b, sizeof(a)) == 0;
}

// Two holes in a square from 4 to 28: one from 8 to 14, and one from 18 to 24.
static void check_cut_edges(void)
{
    static Graph graph;
    const int block = add_square(&graph, 24), hole = add_square(&graph, 6), bevel = graph_add(&graph, NODE_MATERIAL);
    const int left = graph_add(&graph, NODE_MOVE), right = graph_add(&graph, NODE_MOVE);
    const int first = graph_add(&graph, NODE_CUT), second = graph_add(&graph, NODE_CUT);
    const int output = graph_add(&graph, NODE_OUTPUT);
    graph_set(&graph, bevel, 1, 4);
    graph_set(&graph, bevel, 2, 1);
    graph_set(&graph, left, 0, -5);
    graph_set(&graph, right, 0, 5);
    graph_connect(&graph, block, bevel, 0);
    graph_connect(&graph, hole, left, 0);
    graph_connect(&graph, hole, right, 0);
    graph_connect(&graph, bevel, first, 0);
    graph_connect(&graph, left, first, 1);
    graph_connect(&graph, first, second, 0);
    graph_connect(&graph, right, second, 1);
    Image image = picture_of(&graph, second, output);
    check(!same_pixels(&image, 4, 16, 27, 16) && !same_pixels(&image, 4, 16, 16, 16), "the edges have own shades");
    check(same_pixels(&image, 7, 16, 27, 16) && same_pixels(&image, 17, 16, 27, 16), "left of a hole is a right side");
    check(same_pixels(&image, 14, 16, 4, 16) && same_pixels(&image, 24, 16, 4, 16), "right of a hole is a left side");
    image_free(&image);
    graph.nodes[left].hidden = true;
    image = picture_of(&graph, second, output);
    check(same_pixels(&image, 7, 16, 16, 16), "a hidden cutter has no edge");
    check(same_pixels(&image, 17, 16, 27, 16), "and the other hole keeps its own");
    image_free(&image);
    const int outline = graph_add(&graph, NODE_OUTLINE);
    graph_connect(&graph, first, outline, 0);
    graph_connect(&graph, outline, second, 0);
    image = picture_of(&graph, second, output);
    check(same_pixels(&image, 17, 16, 27, 16), "also through an outline");
    image_free(&image);
}

// A hidden cutter changes no pixels, so it may not move or bend anything either.
static void check_cut_sizes(void)
{
    static Graph graph;
    const int block = add_square(&graph, 12), hole = add_square(&graph, 8), stick = add_square(&graph, 5);
    const int move = graph_add(&graph, NODE_MOVE), cut = graph_add(&graph, NODE_CUT);
    const int combine = graph_add(&graph, NODE_COMBINE), taper = graph_add(&graph, NODE_TAPER);
    const int output = graph_add(&graph, NODE_OUTPUT);
    graph_connect(&graph, hole, move, 0);
    graph_connect(&graph, block, cut, 0);
    graph_connect(&graph, cut, taper, 0);
    graph_connect(&graph, cut, combine, 0);
    graph_connect(&graph, stick, combine, 1);
    graph.nodes[hole].hidden = true;
    for (int i = 0; i < 12; i++) {
        const Side side = (Side)(SIDE_ABOVE + i % 4);
        const int source = i < 8 ? combine : taper;
        const bool sideways = side == SIDE_LEFT || side == SIDE_RIGHT;
        // First right behind the stick, and then to one side of it.
        const double aside = i < 4 ? 1 : 5;
        graph_attach(&graph, combine, 1, (Attachment){side, 0, 0});
        graph_set(&graph, taper, 2, i % 4);
        graph_set(&graph, move, 0, side == SIDE_LEFT ? -5 : sideways ? 5 : aside);
        graph_set(&graph, move, 1, side == SIDE_ABOVE ? -5 : sideways ? aside : 5);
        graph_connect(&graph, move, cut, 1);
        Image with = picture_of(&graph, source, output);
        graph.nodes[cut].inputs[1] = NO_NODE;
        Image without = picture_of(&graph, source, output);
        check(same_image(&with, &without), i < 8 ? "attaching ignores the cutter" : "Taper ignores the cutter");
        image_free(&with);
        image_free(&without);
    }
}

// Square 0 goes through Move 1 and Material 2 into Combine 3, together with square 4.
static void check_groups(void)
{
    static Graph graph;
    const int square = add_square(&graph, 9), move = graph_add(&graph, NODE_MOVE);
    const int gold = graph_add(&graph, NODE_MATERIAL), combine = graph_add(&graph, NODE_COMBINE);
    const int other = add_square(&graph, 5), output = graph_add(&graph, NODE_OUTPUT);
    graph_set(&graph, move, 0, 6);
    graph_connect(&graph, square, move, 0);
    graph_connect(&graph, move, gold, 0);
    graph_connect(&graph, gold, combine, 0);
    graph_connect(&graph, other, combine, 1);
    Image before = picture_of(&graph, combine, output), after;
    const Graph start = graph;
    char reason[160];

    check(graph_group(&graph, (bool[GRAPH_MAX_NODES]){[1] = true, [4] = true}, reason, sizeof(reason)) == NO_NODE,
        reason);
    check(graph_group(&graph, (bool[GRAPH_MAX_NODES]){[5] = true}, reason, sizeof(reason)) == NO_NODE, reason);
    check(graph_group(&graph, (bool[GRAPH_MAX_NODES]){0}, reason, sizeof(reason)) == NO_NODE, reason);
    check(memcmp(&graph, &start, sizeof(graph)) == 0, "what is refused changes nothing");

    const int inner = graph_group(&graph, (bool[GRAPH_MAX_NODES]){[1] = true, [2] = true}, reason, sizeof(reason));
    bool chosen[GRAPH_MAX_NODES] = {[3] = true, [4] = true};
    chosen[inner] = true;
    const int outer = graph_group(&graph, chosen, reason, sizeof(reason));
    check(inner == 6 && outer == 7 && graph.nodes[move].group == inner && graph.nodes[gold].group == inner
            && graph.nodes[inner].group == outer && graph.nodes[combine].group == outer
            && graph.nodes[square].group == NO_NODE && graph.nodes[outer].group == NO_NODE,
        "a group can be inside another one");
    int node, input;
    check(graph_group_dot(&graph, inner, 0, &node, &input) && node == move && input == 0
            && !graph_group_dot(&graph, inner, 1, &node, &input),
        "a dot for the line from outside, but not for lines inside");
    check(graph_group_dot(&graph, outer, 0, &node, &input) && node == move
            && !graph_group_dot(&graph, outer, 1, &node, &input),
        "the outer group has the same dot");
    check(graph_box(&graph, move, NO_NODE) == outer && graph_box(&graph, output, NO_NODE) == output
            && graph_box(&graph, move, outer) == inner && graph_box(&graph, move, inner) == move
            && graph_box(&graph, square, outer) == NO_NODE,
        "the box to show, from everywhere");
    check(graph_run(&graph, output, &after) && same_image(&before, &after), "groups don't change the picture");
    image_free(&after);
    check(graph_run_all(&graph, &after) && same_image(&before, &after), "also not in the view of all layers");
    image_free(&after);
    check(!graph_connect(&graph, outer, output, 0), "a group itself can't be connected");

    // The other square goes first, so both groups get a new number.
    graph_remove(&graph, other);
    graph_remove(&graph, inner - 1);
    check(graph.count == 6 && graph.nodes[move].group == outer - 2 && graph.nodes[gold].group == outer - 2
            && graph.nodes[outer - 2].kind == NODE_GROUP,
        "without the inner group, its nodes are in the outer one");
    const int again = graph_group(&graph, (bool[GRAPH_MAX_NODES]){[1] = true, [2] = true}, reason, sizeof(reason));
    check(graph.nodes[again].group == outer - 2, "a new group stays inside the outer one");
    graph_remove(&graph, again);
    // Now Move 1 and Material 2 are in the outer group, and Combine 3 has a free place.
    graph.nodes[move].inputs[0] = NO_NODE;
    check(graph_group_dot(&graph, outer - 2, 0, &node, &input) && node == move
            && !graph_group_dot(&graph, outer - 2, 1, &node, &input),
        "a dot stays without a line, but the free place in Combine is none");
    check(graph_result(&graph, outer - 2) == combine, "the result comes from Combine");
    graph_remove(&graph, outer - 2);
    check(!graph.nodes[move].open[0], "outside of groups, no input is a dot of one");
    check(graph.nodes[move].group == NO_NODE && graph.nodes[combine].group == NO_NODE, "then in none");
    const int free = graph_group(&graph, (bool[GRAPH_MAX_NODES]){[1] = true, [2] = true}, reason, sizeof(reason));
    check(graph_group_dot(&graph, free, 0, &node, &input) && node == move, "a free input is a dot too");
    graph.nodes[graph_add(&graph, NODE_CUT)].group = free;
    check(graph_result(&graph, free) == gold, "what is needed outside stays the result");
    check(graph_group_dot(&graph, free, 2, &node, &input) && input == 1, "a new node inside brings new dots");
    const int alone = graph_group(&graph, (bool[GRAPH_MAX_NODES]){[3] = true}, reason, sizeof(reason));
    graph.nodes[combine].inputs[0] = NO_NODE;
    check(graph_group_dot(&graph, alone, 0, &node, &input) && node == combine && input == 0
            && !graph_group_dot(&graph, alone, 1, &node, &input),
        "a dot of Combine stays without a line, but its free places are none");
    image_free(&before);
}

// Square 0 goes through Material 1 into Move 3. Move 2 is a loose end next to it.
static void check_result(void)
{
    static Graph graph;
    const int square = add_square(&graph, 9), gold = graph_add(&graph, NODE_MATERIAL);
    const int next = graph_add(&graph, NODE_MOVE), user = graph_add(&graph, NODE_MOVE);
    graph_connect(&graph, square, gold, 0);
    graph_connect(&graph, gold, user, 0);
    char reason[160];
    const int inner = graph_group(&graph, (bool[GRAPH_MAX_NODES]){[1] = true}, reason, sizeof(reason));
    bool chosen[GRAPH_MAX_NODES] = {false};
    chosen[inner] = true;
    const int outer = graph_group(&graph, chosen, reason, sizeof(reason));

    graph.nodes[next].group = inner;
    graph_connect(&graph, gold, next, 0);
    check(graph_result(&graph, inner) == gold && graph_result(&graph, outer) == gold, "the old result stays");
    check(graph_use_result(&graph, next, reason, sizeof(reason)) && graph.nodes[user].inputs[0] == next
            && graph.nodes[next].inputs[0] == gold,
        "the line outside comes from the new result, but not the one inside");
    check(graph_result(&graph, inner) == next && graph_result(&graph, outer) == next, "it is the one of both groups");

    const int loop = graph_add(&graph, NODE_MOVE);
    graph.nodes[loop].group = inner;
    graph_connect(&graph, user, loop, 0);
    check(!graph_use_result(&graph, loop, reason, sizeof(reason)) && graph.nodes[user].inputs[0] == next
            && graph_result(&graph, inner) == next,
        reason);
    chosen[inner] = false;
    chosen[outer] = true;
    check(graph_group(&graph, chosen, reason, sizeof(reason)) != NO_NODE, "a loose end inside is no second result");

    graph.nodes[user].inputs[0] = NO_NODE;
    check(graph_result(&graph, inner) == next, "it stays the result without a line");
    graph_use_result(&graph, gold, reason, sizeof(reason));
    check(graph_group(&graph, chosen, reason, sizeof(reason)) != NO_NODE, "a result may also be used inside");
    graph_use_result(&graph, next, reason, sizeof(reason));

    // Now a loose end uses Material 1 too.
    graph.nodes[loop].inputs[0] = gold;
    graph_remove(&graph, next);
    check(graph_result(&graph, inner - 1) == gold && graph_result(&graph, outer - 1) == gold,
        "without it, what it was made from is the result");
    graph_remove(&graph, square);
    check(graph_result(&graph, inner - 2) == gold - 1, "it is still the same with a new number");
    graph_remove(&graph, gold - 1);
    check(graph_result(&graph, inner - 3) == loop - 3, "without that, it is what is left");
}

// Square 0 is outside. Square 1 and Material 2 are in a group, and Combine 3 uses both.
static void check_copy(void)
{
    static Graph graph, copies;
    add_square(&graph, 9);
    const int square = add_square(&graph, 5), gold = graph_add(&graph, NODE_MATERIAL);
    const int combine = graph_add(&graph, NODE_COMBINE), output = graph_add(&graph, NODE_OUTPUT);
    graph_connect(&graph, square, gold, 0);
    graph_connect(&graph, gold, combine, 0);
    graph_connect(&graph, 0, combine, 1);
    char reason[160];
    bool chosen[GRAPH_MAX_NODES] = {[1] = true, [2] = true};
    const int inner = graph_group(&graph, chosen, reason, sizeof(reason));
    const int outer = graph_group(&graph, (bool[GRAPH_MAX_NODES]){[3] = true, [5] = true}, reason, sizeof(reason));
    graph_rename(&graph, outer, "Pair");

    const int kept = graph_copy(&copies, &graph, outer, false);
    check(kept == 4 && copies.count == 5 && copies.nodes[0].group == 3 && copies.nodes[3].group == kept
            && copies.nodes[kept].result == 2 && copies.nodes[2].inputs[0] == 1 && copies.nodes[2].inputs[1] == NO_NODE,
        "a copy has everything inside, but no line from outside");
    int node, input;
    check(graph_group_dot(&copies, kept, 0, &node, &input) && node == 2 && input == 1, "where that line was is a dot");

    const int again = graph_copy(&graph, &copies, kept, true);
    check(strcmp(graph.nodes[again].name, "Pair 2") == 0
            && strcmp(graph.nodes[graph_copy(&graph, &copies, kept, true)].name, "Pair 3") == 0,
        "every copy gets its own name");
    graph_rename(&copies, kept, "Pair 2");
    check(strcmp(graph.nodes[graph_copy(&graph, &copies, kept, true)].name, "Pair 4") == 0, "and no second number");
    graph_connect(&graph, 0, graph_result(&graph, again), 1);
    Image first = picture_of(&graph, combine, output), second = picture_of(&graph, graph_result(&graph, again), output);
    check(same_image(&first, &second), "the copy makes the same picture");
    image_free(&first);
    image_free(&second);

    graph.count = GRAPH_MAX_NODES - 4;
    check(graph_copy(&graph, &copies, kept, true) == NO_NODE && graph.count == GRAPH_MAX_NODES - 4 && inner == 5,
        "without room for all of it, nothing is copied");
}

// Adds a copy of a node and its contents, and tells each of them its original.
static int add_copy(Graph *graph, const Graph *originals, int index)
{
    const int first = graph->count, copy = graph_copy(graph, originals, index, true);
    for (int i = first; i < graph->count; i++) {
        graph->nodes[i].original = i - copy + index;
    }
    return copy;
}

// Box 1 and box 3 have a rectangle inside, 0 and 2. Rectangle 4 is outside.
static void check_names_inside(void)
{
    static Graph graph;
    char reason[160];
    add_square(&graph, 9);
    graph_group(&graph, (bool[GRAPH_MAX_NODES]){[0] = true}, reason, sizeof(reason));
    const int copy = graph_copy(&graph, &graph, 1, true), outside = add_square(&graph, 5);
    const Node *nodes = graph.nodes;
    check(strcmp(nodes[copy].name, "Group 2") == 0 && strcmp(nodes[copy - 1].name, "Rectangle") == 0
            && strcmp(nodes[outside].name, "Rectangle") == 0,
        "every box has names of its own");
    check(graph_rename(&graph, copy, "Rectangle") == false && graph_rename(&graph, outside, "Bite")
            && graph_rename(&graph, copy, "Rectangle"),
        "a box can have the name of a node inside, but not of one next to it");
    const int added = graph_add(&graph, NODE_RECTANGLE);
    graph_put(&graph, added, copy, "Rectangle");
    check(strcmp(nodes[added].name, "Rectangle 2") == 0, "what is put in gets a number if it needs one");

    graph_rename(&graph, 0, "Bite");
    graph_remove(&graph, 1);
    check(strcmp(nodes[0].name, "Bite 2") == 0 && strcmp(nodes[outside - 1].name, "Bite") == 0,
        "so does what is taken out");
    graph_rename(&graph, outside - 1, "Rectangle 2");
    graph_remove(&graph, copy - 1);
    check(strcmp(nodes[1].name, "Rectangle") == 0 && strcmp(nodes[added - 2].name, "Rectangle 3") == 0,
        "the name of a box is free again when it is gone");

    const int outer = graph_group(&graph, (bool[GRAPH_MAX_NODES]){[1] = true}, reason, sizeof(reason));
    const int inner = graph_group(&graph, (bool[GRAPH_MAX_NODES]){[1] = true}, reason, sizeof(reason));
    check(nodes[inner].group == outer && strcmp(nodes[inner].name, "Group") == 0, "a new box counts from its place");
}

// Square 0 is in box 1, and that is in box 2. The second original, 3 to 5, is a copy of the first.
static void check_modify(void)
{
    static Graph graph, originals;
    char reason[160];
    add_square(&originals, 9);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[0] = true}, reason, sizeof(reason));
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[1] = true}, reason, sizeof(reason));
    add_copy(&originals, &originals, 2);
    Node *nodes = graph.nodes;
    const int box = add_copy(&graph, &originals, 2), same = add_copy(&graph, &originals, 2) - 2;
    const int own = add_copy(&graph, &originals, 2) - 2, far = add_copy(&graph, &originals, 5) - 2;
    check(graph_first_original(&originals, nodes[far].original) == 0, "the copy of a copy has the same first original");

    Node before = nodes[own];
    graph_set(&graph, own, 0, 12);
    graph_changed(&graph, &originals, own + 2, own, &before, false);
    check(nodes[same].settings[0] == 9 && originals.nodes[0].settings[0] == 9, "without modify, only one box changes");

    // The width goes past the one of the box that has its own.
    for (int width = 11; width <= 14; width++) {
        before = nodes[0];
        graph_set(&graph, 0, 0, width);
        graph_changed(&graph, &originals, box, 0, &before, true);
    }
    check(originals.nodes[0].settings[0] == 14 && nodes[same].settings[0] == 14 && nodes[far].settings[0] == 14,
        "with modify, the original and all copies change");
    check(nodes[own].settings[0] == 12, "but not what a box has changed itself");
    before = nodes[own];
    nodes[own].hidden = true;
    graph_changed(&graph, &originals, own + 2, own, &before, true);
    check(nodes[same].hidden && nodes[own].settings[0] == 12, "it can still pass on its other changes");
}

// Original 1 is a box with square 0. Original 4 is made from a box that has a copy of it inside.
static void check_modify_inside(void)
{
    static Graph graph, originals;
    char reason[160];
    add_square(&originals, 9);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[0] = true}, reason, sizeof(reason));
    add_copy(&originals, &originals, 1);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[3] = true}, reason, sizeof(reason));
    Node *nodes = graph.nodes;
    const int alone = add_copy(&graph, &originals, 1) - 1, outer = add_copy(&graph, &originals, 4);
    const int inner = outer - 1, square = outer - 2, same = add_copy(&graph, &originals, 4) - 2;

    Node before = nodes[square];
    graph_set(&graph, square, 0, 11);
    graph_changed(&graph, &originals, outer, square, &before, true);
    check(nodes[same].settings[0] == 11 && originals.nodes[2].settings[0] == 11, "the outer original changes");
    check(nodes[alone].settings[0] == 9 && originals.nodes[0].settings[0] == 9, "but not the one of the box inside");

    before = nodes[square];
    nodes[square].hidden = true;
    graph_changed(&graph, &originals, inner, square, &before, true);
    check(nodes[alone].hidden && nodes[same].hidden && originals.nodes[0].hidden && originals.nodes[2].hidden,
        "seen from the box inside, its own original changes, and with it all others");

    const int added = add_square(&graph, 5);
    nodes[added].group = outer;
    before = nodes[added];
    graph_set(&graph, added, 0, 6);
    graph_changed(&graph, &originals, outer, added, &before, true);
    check(nodes[added].settings[0] == 6 && originals.nodes[0].settings[0] == 9, "a node without an original is alone");
}

// Original 1 is a box with square 0. Original 3 is a copy of it, inside of box 4.
static void check_add_to_original(void)
{
    static Graph graph, originals, before;
    char reason[160];
    add_square(&originals, 9);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[0] = true}, reason, sizeof(reason));
    add_copy(&originals, &originals, 1);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[3] = true}, reason, sizeof(reason));
    Node *nodes = graph.nodes;
    const int plain = add_copy(&graph, &originals, 1), outer = add_copy(&graph, &originals, 4), inner = outer - 1;

    // Added in the box that is a copy of a copy.
    const int added = add_square(&graph, 5);
    graph_put(&graph, added, inner, "Rectangle");
    check(graph_add_to_original(&graph, &originals, (Added){added, 1, added}, reason, sizeof(reason)), "added");
    check(graph.count == added + 2 && nodes[added + 1].group == plain, "only the other box gets one");
    check(originals.count == 7 && originals.nodes[5].group == 1 && originals.nodes[6].group == 3, "both originals too");
    check(strcmp(nodes[added].name, nodes[added + 1].name) == 0, "in another box, the copy has the same name");
    Node old = nodes[added];
    graph_set(&graph, added, 0, 7);
    graph_changed(&graph, &originals, inner, added, &old, true);
    check(nodes[added + 1].settings[0] == 7 && originals.nodes[6].settings[0] == 7, "they are linked");

    // A whole box, with its contents.
    add_square(&originals, 3);
    const int other = graph_group(&originals, (bool[GRAPH_MAX_NODES]){[7] = true}, reason, sizeof(reason));
    const int box = add_copy(&graph, &originals, other), count = graph.count;
    nodes[box].group = plain;
    graph_rename(&graph, inner - 1, originals.nodes[other].name);
    check(graph_add_to_original(&graph, &originals, (Added){box - 1, 2, box}, reason, sizeof(reason)), "a box added");
    check(graph.count == count + 2 && nodes[count + 1].group == inner && nodes[count].group == count + 1, "all of it");
    check(graph_first_original(&originals, nodes[count].original) == 7, "which still have their own original");
    check(strcmp(nodes[count + 1].name, nodes[inner - 1].name) != 0, "a name that is taken there gets a number");

    // The outer box contains a copy of the inner one, so it can't go in there.
    const int again = add_copy(&graph, &originals, 4), size = graph.count - count - 2;
    nodes[again].group = plain;
    before = graph;
    const Added loop = {count + 2, size, again};
    check(!graph_add_to_original(&graph, &originals, loop, reason, sizeof(reason)) && strstr(reason, "itself") != NULL
            && memcmp(&before, &graph, sizeof(graph)) == 0, "no box is inside of itself");

    graph.count = count + 2;
    while (graph.count < GRAPH_MAX_NODES) {
        add_square(&graph, 5);
    }
    nodes[GRAPH_MAX_NODES - 1].group = plain;
    const Added last = {GRAPH_MAX_NODES - 1, 1, GRAPH_MAX_NODES - 1};
    check(!graph_add_to_original(&graph, &originals, last, reason, sizeof(reason)), "a full graph takes no more");
}

// Original box 3 has the squares 0 and 1, and Combine 2 as its result, with only square 0 in it.
static void check_line_changed(void)
{
    static Graph graph, originals;
    char reason[160] = "";
    add_square(&originals, 9);
    add_square(&originals, 5);
    graph_add(&originals, NODE_COMBINE);
    graph_connect(&originals, 0, 2, 0);
    originals.count = 3;
    const bool all[GRAPH_MAX_NODES] = {[2] = true, [0] = true};
    graph_group(&originals, all, reason, sizeof(reason));
    originals.nodes[1].group = 3;
    // Original box 7 is a copy of it, inside of box 8.
    add_copy(&originals, &originals, 3);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[7] = true}, reason, sizeof(reason));
    Node *nodes = graph.nodes;
    const int box = add_copy(&graph, &originals, 3), plain = add_copy(&graph, &originals, 3) - 3;
    const int own = add_copy(&graph, &originals, 3) - 3, far = add_copy(&graph, &originals, 8) - 4;
    const int user = graph_add(&graph, NODE_MOVE);
    graph_connect(&graph, plain + 2, user, 0);
    // In each of these two, one of the squares is deleted, so Combine moves down to 1.
    const int without_1 = add_copy(&graph, &originals, 3) - 3;
    graph_remove(&graph, without_1 + 1);
    const int without_0 = add_copy(&graph, &originals, 3) - 3;
    graph_remove(&graph, without_0);

    graph_set_line(&graph, own, own + 2, 1);
    nodes[plain + 2].hidden_inputs[1] = true;
    graph_set_line(&graph, 1, 2, 1);
    check(graph_line_changed(&graph, &originals, box, 2, 1, reason, sizeof(reason)), "a line goes to the original");
    check(originals.nodes[2].inputs[1] == 1 && originals.nodes[6].inputs[1] == 5, "to its copy in another original");
    check(nodes[plain + 2].inputs[1] == plain + 1 && nodes[far + 2].inputs[1] == far + 1, "and to the copies of both");
    check(!nodes[plain + 2].hidden_inputs[1], "where the new object is visible");
    check(nodes[own + 2].inputs[1] == own, "but not to a box with another line");

    graph_set_line(&graph, 1, 2, 0);
    graph_line_changed(&graph, &originals, box, 2, 0, reason, sizeof(reason));
    check(nodes[plain + 2].inputs[0] == plain + 1, "a line is exchanged");
    check(nodes[without_1 + 1].inputs[0] == without_1 && nodes[without_0 + 1].inputs[0] == NO_NODE,
        "but not where one of the two nodes is deleted");

    graph_set_line(&graph, NO_NODE, 2, 0);
    graph_line_changed(&graph, &originals, box, 2, 0, reason, sizeof(reason));
    check(nodes[plain + 2].inputs[0] == NO_NODE && nodes[far + 2].inputs[0] == NO_NODE, "a line is taken away");

    graph_use_result(&graph, 1, reason, sizeof(reason));
    check(graph_line_changed(&graph, &originals, box, box, GRAPH_RESULT, reason, sizeof(reason)), "a new result");
    check(graph_result(&graph, plain + 3) == plain + 1 && nodes[user].inputs[0] == plain + 1, "with the lines from it");
    check(graph_result(&graph, far + 4) == far + 1 && originals.nodes[8].result == 5, "through the box around it");

    const int added = add_square(&graph, 3);
    nodes[added].group = box;
    graph_set_line(&graph, added, 2, 0);
    check(!graph_line_changed(&graph, &originals, box, 2, 0, reason, sizeof(reason))
            && strstr(reason, "isn't in the original") != NULL && nodes[plain + 2].inputs[0] == NO_NODE,
        "a node of only one box can't be connected in the others");
}

// Original box 4 has the squares 0 to 2, in this order in Combine 3. Box 9, a copy of it, is in box 10.
static void check_row_changed(void)
{
    static Graph graph, originals;
    char reason[160] = "";
    for (int i = 0; i < 3; i++) {
        add_square(&originals, 9);
    }
    graph_add(&originals, NODE_COMBINE);
    for (int i = 0; i < 3; i++) {
        graph_connect(&originals, i, 3, i);
    }
    const bool all[GRAPH_MAX_NODES] = {true, true, true, true};
    graph_group(&originals, all, reason, sizeof(reason));
    add_copy(&originals, &originals, 4);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[9] = true}, reason, sizeof(reason));
    Node *nodes = graph.nodes;
    const int box = add_copy(&graph, &originals, 4), plain = add_copy(&graph, &originals, 4) - 4;
    const int own = add_copy(&graph, &originals, 4) - 4, far = add_copy(&graph, &originals, 10) - 5;
    const Node *mine = &nodes[own + 3], *other = &nodes[plain + 3], *inner = &nodes[far + 3];

    // The own order here is 1, 0, 2, so the object of row 0 is in row 1.
    graph_move_input(&graph, own + 3, 0, 1);
    nodes[3].hidden_inputs[0] = true;
    const RowChange eye = {ROW_EYE, 0, 0};
    check(graph_row_changed(&graph, &originals, box, 3, eye, reason, sizeof(reason)), "an eye goes to the original");
    check(other->hidden_inputs[0] && inner->hidden_inputs[0], "and to all copies");
    check(mine->hidden_inputs[1] && !mine->hidden_inputs[0], "to the same object, wherever it is");
    nodes[plain + 3].hidden_inputs[1] = true;
    graph_row_changed(&graph, &originals, box, 3, (RowChange){ROW_EYE, 1, 1}, reason, sizeof(reason));
    check(other->hidden_inputs[1], "but an own eye stays, if the original is the same as before");

    graph_move_input(&graph, 3, 0, 2);
    const RowChange moved = {ROW_MOVED, 2, 0};
    check(graph_row_changed(&graph, &originals, box, 3, moved, reason, sizeof(reason)), "the order changes");
    check(other->inputs[0] == plain + 1 && other->inputs[1] == plain + 2 && other->inputs[2] == plain, "in a copy");
    check(inner->inputs[2] == far && originals.nodes[8].inputs[2] == 5, "and in a copy of a copy");
    check(nodes[3].inputs[2] == 0 && mine->inputs[2] == own + 2, "not again here, and not in another order");

    // Now it is 1, 2, 0. The distance of plain is its own.
    graph_attach(&graph, plain + 3, 0, (Attachment){SIDE_LEFT, 1, 4});
    graph_attach(&graph, 3, 0, (Attachment){SIDE_ABOVE, 2, 3});
    const RowChange attached = {ROW_ATTACHED, 0, 0};
    check(graph_row_changed(&graph, &originals, box, 3, attached, reason, sizeof(reason)), "attaching");
    check(inner->attached[0].side == SIDE_ABOVE && inner->attached[0].to == 2 && inner->attached[0].distance == 3,
        "an object is attached in the copies");
    check(mine->attached[0].side == SIDE_ABOVE && mine->attached[0].to == 1, "to the same one in another order");
    check(other->attached[0].side == SIDE_LEFT, "but not if it was attached there already");

    const int added = add_square(&graph, 3);
    nodes[added].group = box;
    graph_set_line(&graph, added, 3, 3);
    nodes[3].hidden_inputs[3] = true;
    check(!graph_row_changed(&graph, &originals, box, 3, (RowChange){ROW_EYE, 3, 3}, reason, sizeof(reason))
            && strstr(reason, "other objects") != NULL, "an object that only this box has");

    // With one object in two rows, a second move would fit too.
    graph_set_line(&graph, 1, 3, 1);
    graph_set_line(&originals, 1, 3, 1);
    nodes[3].hidden_inputs[0] = true;
    graph_move_input(&graph, 3, 0, 1);
    graph_row_changed(&graph, &originals, box, 3, (RowChange){ROW_MOVED, 1, 0}, reason, sizeof(reason));
    check(nodes[3].hidden_inputs[1] && !nodes[3].hidden_inputs[0], "the box itself is not changed again");
}

// Original box 3 has square 0, and Move 1 and 2 after it. Box 7, a copy of it, is inside of box 8.
static void check_delete_original(void)
{
    static Graph graph, originals;
    char reason[160] = "";
    add_square(&originals, 9);
    graph_connect(&originals, 0, graph_add(&originals, NODE_MOVE), 0);
    graph_connect(&originals, 1, graph_add(&originals, NODE_MOVE), 0);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){true, true, true}, reason, sizeof(reason));
    add_copy(&originals, &originals, 3);
    graph_group(&originals, (bool[GRAPH_MAX_NODES]){[7] = true}, reason, sizeof(reason));
    // The boxes begin at 0, 4 and 8, and 13 is in the first one only.
    const int box = add_copy(&graph, &originals, 3);
    add_copy(&graph, &originals, 3);
    add_copy(&graph, &originals, 8);
    graph.nodes[add_square(&graph, 5)].group = box;

    bool in_graph[GRAPH_MAX_NODES] = {false}, in_originals[GRAPH_MAX_NODES] = {false};
    graph_mark_copies(&graph, &originals, box, 13, in_graph, in_originals);
    check(!in_graph[13] && !in_originals[0], "a node of only this box marks nothing");
    graph_mark_copies(&graph, &originals, box, 1, in_graph, in_originals);
    int count = 0;
    for (int i = 0; i < GRAPH_MAX_NODES; i++) {
        count += in_graph[i] + in_originals[i];
    }
    check(in_graph[1] && in_graph[5] && in_graph[9] && in_originals[1] && in_originals[5] && count == 5,
        "the original of a node and all copies are marked, and nothing else");

    for (int i = GRAPH_MAX_NODES - 1; i >= 0; i--) {
        if (in_graph[i]) {
            graph_remove(&graph, i);
        }
        if (in_originals[i]) {
            graph_remove_original(&graph, &originals, i);
        }
    }
    check(graph.count == 11 && originals.count == 7 && originals.nodes[1].inputs[0] == 0, "they are gone everywhere");
    // Now the second Move is 1, 4 and 7, and 1 and 4 in the originals.
    graph_show_setting(&graph, &originals, 4, 1, true);
    check(graph.nodes[1].shown[1] && graph.nodes[4].shown[1] && graph.nodes[7].shown[1] && originals.nodes[4].shown[1],
        "every copy shows the same setting on its box");
    check(!graph.nodes[1].shown[0] && !graph.nodes[0].shown[1] && !originals.nodes[0].shown[1], "and no other");
    const Node before = graph.nodes[1];
    graph_set(&graph, 1, 0, 6);
    graph_changed(&graph, &originals, 2, 1, &before, true);
    check(originals.nodes[1].settings[0] == 6 && originals.nodes[4].settings[0] == 6 && graph.nodes[4].settings[0] == 6
            && graph.nodes[7].settings[0] == 6, "the others still know their originals");
    graph_remove_original(&graph, &originals, 0);
    check(graph.nodes[0].original == NO_NODE && graph_first_original(&originals, graph.nodes[6].original) == 2,
        "a copy that stays goes on with what is left");
}

static void check_combine_eyes(void)
{
    static Graph graph;
    const int star = graph_add(&graph, NODE_POLYGON), ball = graph_add(&graph, NODE_ELLIPSE);
    const int move = graph_add(&graph, NODE_MOVE), combine = graph_add(&graph, NODE_COMBINE);
    graph_set(&graph, move, 0, 8);
    graph_connect(&graph, star, move, 0);
    graph_connect(&graph, star, combine, 0);
    graph_connect(&graph, move, combine, 1);
    graph_connect(&graph, ball, combine, 2);
    Graph without = graph;
    without.nodes[combine].inputs[0] = NO_NODE;
    graph.nodes[combine].hidden_inputs[0] = true;
    Image hidden = {0}, expected = {0};
    check(graph_run_all(&graph, &hidden) && graph_run_all(&without, &expected) && same_image(&hidden, &expected),
        "a hidden object of Combine doesn't show, but the same star elsewhere does");
    image_free(&hidden);
    image_free(&expected);

    Layer layers[4];
    check(graph_layers(&graph, layers, 4) == 2, "both shapes are still layers");
    graph_move_input(&graph, combine, 0, 2);
    graph.nodes[combine].hidden_inputs[0] = true;
    check(graph.nodes[combine].hidden_inputs[2] && graph_layers(&graph, layers, 4) == 1 && layers[0].node == ball,
        "a shape that is hidden everywhere is not a layer");
}

// A Layer node must not change the picture, wherever it is.
static void check_layer_node(void)
{
    const NodeKind chain[] = {NODE_COMBINE, NODE_ROTATE, NODE_OUTLINE, NODE_OUTPUT};
    Image images[5] = {0};
    bool ran = true;
    for (int place = 0; place < 5; place++) {
        Graph graph = {0};
        int last = graph_add(&graph, NODE_POLYGON);
        const int block = graph_add(&graph, NODE_RECTANGLE);
        for (int i = 0; i < 4; i++) {
            // The last round has no Layer node.
            if (i == place) {
                const int layer = graph_add(&graph, NODE_LAYER);
                ran = ran && graph_connect(&graph, last, layer, 0);
                last = layer;
            }
            const int next = graph_add(&graph, chain[i]);
            ran = ran && graph_connect(&graph, last, next, 0) && (i > 0 || graph_connect(&graph, block, next, 1));
            last = next;
        }
        ran = ran && graph_run(&graph, last, &images[place]) && same_image(&images[0], &images[place]);
    }
    check(ran, "a Layer node doesn't change the picture");
    for (int i = 0; i < 5; i++) {
        image_free(&images[i]);
    }
}

// One ball is used in two Layer nodes and once without.
static void check_layers(void)
{
    static Graph graph;
    const int ball = graph_add(&graph, NODE_ELLIPSE), combine = graph_add(&graph, NODE_COMBINE);
    bool ran = graph_set(&graph, ball, 0, 6) && graph_set(&graph, ball, 1, 6)
        && graph_connect(&graph, ball, combine, 0);
    for (int i = 1; i < 3; i++) {
        const int move = graph_add(&graph, NODE_MOVE), layer = graph_add(&graph, NODE_LAYER);
        ran = ran && graph_set(&graph, move, 0, i == 1 ? -10 : 10) && graph_connect(&graph, ball, move, 0)
            && graph_connect(&graph, move, layer, 0) && graph_connect(&graph, layer, combine, i);
    }
    Layer layers[4];
    Image all, one;
    ran = ran && graph_layers(&graph, layers, 4) == 3 && graph_run_all(&graph, &all);
    for (int i = 0; ran && i < 3; i++) {
        ran = graph_run_layer(&graph, layers[i], &one) && count_pixels(&one) * 3 == count_pixels(&all)
            && image_get(&one, i == 0 ? 16 : i == 1 ? 6 : 26, 16).a > 0;
        image_free(&one);
    }
    check(ran && layers[0].node == ball, "one shape can be several layers");

    const int outer = graph_add(&graph, NODE_LAYER);
    ran = graph_connect(&graph, combine, outer, 0) && graph_layers(&graph, layers, 4) == 1 && layers[0].node == outer
        && graph_run_layer(&graph, layers[0], &one);
    check(ran && same_image(&all, &one), "the last Layer node makes one layer of everything");
    image_free(&one);
    image_free(&all);

    graph.nodes[ball].hidden = true;
    check(graph_layers(&graph, layers, 4) == 0, "a Layer node without a visible shape is left out");
}

// A small ball in front of a large one. The kinds are the way of the small one to Combine.
static Image draw_balls(const NodeKind kinds[2], bool line_around_all)
{
    static Graph graph;
    int last = graph_add(&graph, NODE_ELLIPSE);
    const int large = graph_add(&graph, NODE_ELLIPSE), combine = graph_add(&graph, NODE_COMBINE);
    graph_set(&graph, last, 0, 8);
    graph_set(&graph, last, 1, 8);
    for (int i = 0; i < 2; i++) {
        const int next = graph_add(&graph, kinds[i]);
        graph_connect(&graph, last, next, 0);
        last = next;
    }
    graph_connect(&graph, large, combine, 0);
    graph_connect(&graph, last, combine, 1);
    const int outline = graph_add(&graph, NODE_OUTLINE), output = graph_add(&graph, NODE_OUTPUT);
    graph_connect(&graph, combine, outline, 0);
    return picture_of(&graph, line_around_all ? outline : combine, output);
}

static void check_outline(void)
{
    const NodeKind users[] = {NODE_ROTATE, NODE_COLORIZE, NODE_MATERIAL, NODE_SHADE, NODE_LAYER};
    bool same = true;
    for (int i = 0; i < 5; i++) {
        Image before = draw_balls((NodeKind[]){NODE_OUTLINE, users[i]}, true);
        Image after = draw_balls((NodeKind[]){users[i], NODE_OUTLINE}, true);
        same = same && same_image(&before, &after);
        image_free(&before);
        image_free(&after);
    }
    check(same, "other nodes work before and after Outline");

    Image none = draw_balls((NodeKind[]){NODE_LAYER, NODE_LAYER}, false);
    Image one = draw_balls((NodeKind[]){NODE_LAYER, NODE_OUTLINE}, false);
    const Color line = image_get(&one, 11, 16);
    check(line.r == 24 && line.g == 20 && line.b == 37 && count_pixels(&one) == count_pixels(&none),
        "a line around the small ball lies on the large one");
    Image all = draw_balls((NodeKind[]){NODE_LAYER, NODE_LAYER}, true);
    Image twice = draw_balls((NodeKind[]){NODE_LAYER, NODE_OUTLINE}, true);
    check(count_pixels(&all) > count_pixels(&none) && count_pixels(&all) == count_pixels(&twice)
            && !same_image(&all, &twice),
        "with a line around both, it is still there");
    image_free(&none);
    image_free(&one);
    image_free(&all);
    image_free(&twice);
}

int main(void)
{
    check_empty_inputs();
    check_missing_shapes();
    check_left_out_nodes();
    check_single_parts();
    check_one_node();
    check_every_node();
    check_signs();
    check_all_layers();
    check_hidden_parts();
    check_combine();
    check_nested_groups();
    check_cut();
    check_cut_sizes();
    check_cut_edges();
    check_groups();
    check_result();
    check_copy();
    check_names_inside();
    check_modify();
    check_modify_inside();
    check_add_to_original();
    check_line_changed();
    check_row_changed();
    check_delete_original();
    check_combine_eyes();
    check_layer_node();
    check_layers();
    check_outline();

    // Added back to front, so running them by number would not work.
    static Graph graph;
    const int outline = graph_add(&graph, NODE_OUTLINE);
    const int outlined_result = graph_add(&graph, NODE_OUTPUT);
    const int plain_result = graph_add(&graph, NODE_OUTPUT);
    const int fire_result = graph_add(&graph, NODE_OUTPUT);
    const int classic = graph_add(&graph, NODE_COLORIZE);
    const int fire = graph_add(&graph, NODE_COLORIZE);
    const int shade = graph_add(&graph, NODE_SHADE);
    const int rotate = graph_add(&graph, NODE_ROTATE);
    const int combine = graph_add(&graph, NODE_COMBINE);
    const int guard = add_sword(&graph, combine), blade = guard + 1, pommel = guard + 3;
    graph.nodes[combine].inputs[3] = NO_NODE;
    graph_set(&graph, classic, 0, 0);
    graph_set(&graph, fire, 0, 1);
    graph_connect(&graph, combine, rotate, 0);
    graph_connect(&graph, rotate, shade, 0);
    graph_connect(&graph, shade, classic, 0);
    graph_connect(&graph, classic, plain_result, 0);
    graph_connect(&graph, shade, fire, 0);
    graph_connect(&graph, fire, fire_result, 0);
    graph_connect(&graph, classic, outline, 0);
    graph_connect(&graph, outline, outlined_result, 0);

    Image sword, plain, burning, shorter, none;
    check(graph_run(&graph, outlined_result, &shorter), "a sword without a pommel can be made");
    image_free(&shorter);
    graph_connect(&graph, pommel, combine, 3);
    graph_add(&graph, NODE_ROTATE);
    check(graph_run(&graph, outlined_result, &sword), "a node that isn't needed may be unconnected");
    check(png_save(&sword, OUTPUT_DIR "/graph.png"), "saved " OUTPUT_DIR "/graph.png");

    check(graph_run(&graph, plain_result, &plain), "another result can be asked for");
    check(plain.width == 32 && !same_image(&plain, &sword), "and has no outline");
    check(graph_run(&graph, fire_result, &burning) && !same_image(&burning, &plain),
        "one Shade node can feed two Colorize nodes");
    check(png_save(&burning, OUTPUT_DIR "/graph_fire.png"), "saved " OUTPUT_DIR "/graph_fire.png");

    check(count_loose(&burning) == 0, "a sword without an outline has no loose pixels");

    graph_set(&graph, blade, 1, 11);
    check(graph_run(&graph, outlined_result, &shorter) && !same_image(&shorter, &sword),
        "a setting changes the picture");
    check(!graph_run(&graph, blade, &none), "a shape alone is not an image");
    check(!graph_run(&graph, NO_NODE, &none) && !graph_run(&graph, graph.count, &none), "nor is a missing node");

    image_free(&sword);
    image_free(&plain);
    image_free(&burning);
    image_free(&shorter);
    return failures == 0 ? 0 : 1;
}
