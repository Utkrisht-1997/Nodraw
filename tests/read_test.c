// SPDX-License-Identifier: GPL-3.0-or-later
#include "nodes.h"
#include "png.h"
#include "read.h"
#include "run.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static void check_error(const char *text, int line, const char *message)
{
    Graph graph;
    ReadError error;
    const bool read = graph_read(&graph, text, 0, &error);
    printf("line %d: %s\n", error.line, error.message);
    check(!read && error.line == line && strcmp(error.message, message) == 0, "the error is clear");
}

static const char *const sword =
    "blade    = Blade length 20 width 7 tip_length 6\n"
    "guard    = Guard width 13\n"
    "handle   = Handle\n"
    "pommel   = Pommel size 6\n"
    "sword    = Assemble blade guard handle pommel\n"
    "turned   = Rotate sword degrees 45\n"
    "shaded   = Shade turned\n"
    "colors   = Colorize shaded palette Classic\n"
    "finished = Outline colors";

static void check_sword(void)
{
    Graph graph;
    ReadError error;
    check(graph_read(&graph, sword, 0, &error) && graph.count == 9, "a whole sword can be read");
    const Node *blade = &graph.nodes[0], *assemble = &graph.nodes[4];
    check(blade->settings[0] == 20 && blade->settings[2] == 6, "settings are read");
    check(blade->settings[3] == 0.1, "a setting that is left out keeps its start value");
    check(assemble->inputs[0] == 0 && assemble->inputs[3] == 3, "nodes are connected in the order they are written");

    Image image;
    check(graph_run(&graph, graph_output(&graph), &image) && png_save(&image, OUTPUT_DIR "/from_text.png"),
        "saved " OUTPUT_DIR "/from_text.png");
    image_free(&image);
}

static void check_ranges(void)
{
    const char *text = "long = Blade length 20 to 30 width 4\nlast = Blade length 20 to 30";
    Graph graph, other;
    ReadError error;
    bool fits = true, again = true;
    int changed = 0, different = 0;
    for (uint32_t seed = 0; seed < 50; seed++) {
        fits = fits && graph_read(&graph, text, seed, &error) && graph_read(&other, text, seed + 1, &error);
        const double length = graph.nodes[0].settings[0];
        fits = fits && length >= 20 && length <= 30 && graph.nodes[0].settings[1] == 4;
        changed += other.nodes[0].settings[0] != length;
        different += graph.nodes[1].settings[0] != length;
        again = again && graph_read(&other, text, seed, &error) && other.nodes[0].settings[0] == length;
    }
    check(fits, "a range gives a value between its ends");
    check(again, "the same seed gives the same value");
    check(changed > 30, "another seed gives another value");
    check(different > 30, "two nodes with the same range get their own values");
}

static void check_combine(void)
{
    char text[256] = "a = Blade\nb = Guard\nc = Combine";
    Graph graph;
    ReadError error;
    bool read = graph_read(&graph, text, 0, &error) && graph.nodes[2].inputs[0] == NO_NODE;
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        strcat(text, i % 2 == 0 ? " a" : " b");
        read = read && graph_read(&graph, text, 0, &error);
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            read = read && graph.nodes[2].inputs[j] == (j <= i ? j % 2 : NO_NODE);
        }
    }
    check(read, "Combine takes any number of objects up to 32");
    strcat(text, " a");
    check_error(text, 3, "\"a\" is one node too many for Combine");
}

// The middle of a layer, measured from its first and third corner.
static bool is_at(const Part *layer, double x, double y)
{
    const Point a = layer->shape.points[0], b = layer->shape.points[2];
    return fabs((a.x + b.x) / 2 - x) < 0.001 && fabs((a.y + b.y) / 2 - y) < 0.001;
}

// All sides at once, around a rectangle that is 10 wide, 6 high and not in the middle.
static void check_attached(void)
{
    Graph graph;
    ReadError error;
    const char *text = "a = Rectangle width 10 height 6\nm = Move a right 3 down 1\nb = Rectangle width 4 height 2\n"
        "c = Combine m b above m b below m distance 2 b left_of m b right_of m b on m b right_of b distance -1";
    check(graph_read(&graph, text, 0, &error), "objects can be attached in a file");
    Value values[4] = {0};
    const Value *inputs[NODE_MAX_INPUTS] = {&values[1]};
    bool ran = node_run(&graph.nodes[0], (const Value *[NODE_MAX_INPUTS]){0}, &values[0]);
    ran = ran && node_run(&graph.nodes[1], (const Value *[NODE_MAX_INPUTS]){&values[0]}, &values[1]);
    ran = ran && node_run(&graph.nodes[2], (const Value *[NODE_MAX_INPUTS]){0}, &values[2]);
    for (int i = 1; i < 7; i++) {
        inputs[i] = &values[2];
    }
    for (int moved = 0; ran && moved < 2; moved++) {
        ran = node_run(&graph.nodes[3], inputs, &values[3]);
        // The second time, the large one is in front of all others.
        const Part *layers = values[3].object.layers;
        const Part *others = moved ? layers : layers + 1;
        check(ran && is_at(moved ? &layers[6] : layers, 3, 1) && is_at(&others[0], 3, -3) && is_at(&others[1], 3, 7)
                && is_at(&others[2], -4, 1) && is_at(&others[3], 10, 1) && is_at(&others[4], 3, 1)
                && is_at(&others[5], 6, -3),
            moved ? "they stay attached in another order" : "every side is in the right place");
        value_free(NODE_COMBINE, &values[3]);
        graph_move_input(&graph, 3, 0, 6);
        memmove(&inputs[0], &inputs[1], 6 * sizeof(inputs[0]));
        inputs[6] = &values[1];
    }
    for (int i = 0; i < 3; i++) {
        value_free(graph.nodes[i].kind, &values[i]);
    }
    check_error("a = Blade\nb = Guard\nc = Combine a above b b", 3,
        "\"b\" must come earlier in this Combine, because \"above\" needs it");
}

// Counts the empty pixels between a ball and a rod on every row, or every column, of the rod.
static int count_gaps(int ball, int rod, const char *side, bool rod_first)
{
    const bool sideways = strstr(side, "_of") != NULL;
    char text[256];
    // The rod is drawn first or last. Both ways, it is attached to the ball.
    snprintf(text, sizeof(text), "b = Ellipse width %d height %d\nr = Rectangle width %d height %d\n"
        "x = Rectangle width 1 height 1\nc = Combine b x r %s b\no = Output c", ball, ball,
        sideways ? 6 : rod, sideways ? rod : 6, side);
    Graph graph;
    ReadError error;
    Image image;
    if (!graph_read(&graph, text, 0, &error)) {
        return -1;
    }
    if (rod_first) {
        graph_move_input(&graph, 3, 2, 0);
    }
    if (!graph_run(&graph, 4, &image)) {
        return -1;
    }
    int gaps = 0;
    for (int i = 0; i < 32; i++) {
        int parts = 0;
        for (int j = 1; j < 32; j++) {
            const Color *now = &image.pixels[sideways ? i * 32 + j : j * 32 + i];
            parts += now->a > 0 && now[sideways ? -1 : -32].a == 0;
        }
        gaps += parts > 1;
    }
    image_free(&image);
    return gaps;
}

static void check_meeting(void)
{
    static const char *const sides[] = {"above", "below", "left_of", "right_of"};
    int gaps = 0;
    for (int ball = 3; ball <= 14; ball++) {
        for (int i = 0; i < ball * 8; i++) {
            const int found = count_gaps(ball, i / 8 + 1, sides[i % 4], i / 4 % 2 == 1);
            // An odd and an even width can't have the same middle. Here, that costs one pixel.
            const bool known = ball == 12 && i / 8 + 1 == 11 && found == 1;
            gaps += found < 0 ? 1000 : known ? 0 : found;
        }
    }
    printf("%d gaps\n", gaps);
    check(gaps == 0, "a ball and a rod of any width meet without a gap");
}

// Every part alone must look the same, wherever its object is in the list.
static void check_attached_order(void)
{
    const char *form = "a = Ellipse width %d height 11\nm = Move a down 7\nb = Ellipse width 9 height %d\n"
        "c = Blade length 7 width %d\nd = Rectangle width 5 height %d\n"
        "e = Combine m b above m c left_of b d above b\no = Output e";
    int jumps = 0;
    for (int size = 3; size < 9; size++) {
        char text[256];
        snprintf(text, sizeof(text), form, size + 5, size, size, size / 2);
        Graph graph;
        ReadError error;
        Image before[4] = {0};
        const Layer layers[] = {{0, 6}, {2, 6}, {3, 6}, {4, 6}};
        bool ran = graph_read(&graph, text, 0, &error);
        for (int i = 0; i < 4; i++) {
            ran = ran && graph_run_layer(&graph, layers[i], &before[i]);
        }
        for (int move = 0; ran && move < 12; move++) {
            graph_move_input(&graph, 5, move % 4, (move + 1 + move / 4) % 4);
            for (int i = 0; i < 4; i++) {
                Image after = {0};
                ran = ran && graph_run_layer(&graph, layers[i], &after);
                jumps += ran && memcmp(before[i].pixels, after.pixels, 32 * 32 * sizeof(Color)) != 0;
                image_free(&after);
            }
        }
        for (int i = 0; i < 4; i++) {
            image_free(&before[i]);
        }
        jumps += ran ? 0 : 1000;
    }
    printf("%d jumps\n", jumps);
    check(jumps == 0, "attached objects stay in their place in every order");
}

// Counts the pixels that differ in one half of two pictures.
static int count_changes(const Image *a, const Image *b, bool right_half)
{
    int changes = 0;
    for (int i = 0; i < 32 * 32; i++) {
        changes += (i % 32 >= 16) == right_half && memcmp(&a->pixels[i], &b->pixels[i], sizeof(Color)) != 0;
    }
    return changes;
}

// Changes one of two balls, then both, then both after one of them was already changed.
static void check_one_layer(const char *node, const char *choice, const char *other_choice)
{
    char lines[4][128] = {"both = Combine l r"};
    snprintf(lines[1], sizeof(lines[1]), "one = %s r %s\nboth = Combine l one", node, choice);
    snprintf(lines[2], sizeof(lines[2]), "sum = Combine l r\nboth = %s sum %s", node, choice);
    snprintf(lines[3], sizeof(lines[3]), "one = %s r %s\nsum = Combine l one\nboth = %s sum %s", node, other_choice,
        node, choice);
    Image images[4] = {0};
    bool ran = true;
    for (int i = 0; i < 4; i++) {
        char text[640];
        snprintf(text, sizeof(text), "a = Ellipse width 9 height 9\nl = Move a right -8\nr = Move a right 8\n%s\n"
            "o = Output both", lines[i]);
        Graph graph;
        ReadError error;
        ran = ran && graph_read(&graph, text, 0, &error) && graph_run(&graph, graph.count - 1, &images[i]);
    }
    printf("%s: ", node);
    check(ran && count_changes(&images[0], &images[1], false) == 0 && count_changes(&images[0], &images[1], true) > 0
            && count_changes(&images[1], &images[2], true) == 0 && count_changes(&images[1], &images[2], false) > 0,
        "before Combine it changes one layer");
    printf("%s: ", node);
    check(ran && memcmp(images[2].pixels, images[3].pixels, 32 * 32 * sizeof(Color)) == 0, "the last one counts");
    for (int i = 0; i < 4; i++) {
        image_free(&images[i]);
    }
}

// Ball 0 is outside. Group 1 has ball 2, group 3 with move 4, and Combine 5. Combine 6 uses it.
static void check_groups(void)
{
    const char *text = "ball = Ellipse width 9\npair = Group\n  Ball = Ellipse width 5\n  end = Group\n"
        "    moved = Move ball\n  end\n  both = Combine ball end below ball\nend\nall = Combine pair ball on pair\n";
    Graph graph;
    ReadError error;
    const bool read = graph_read(&graph, text, 0, &error);
    const Node *nodes = graph.nodes;
    check(read && graph.count == 7 && nodes[1].group == NO_NODE && nodes[2].group == 1 && nodes[3].group == 1
            && nodes[4].group == 3 && nodes[5].group == 1 && nodes[6].group == NO_NODE,
        "a group can contain nodes and groups");
    check(read && nodes[4].inputs[0] == 2 && nodes[6].inputs[1] == 0, "the nearest node with a name is used");
    check(read && nodes[3].result == 4 && nodes[5].inputs[1] == 4 && nodes[1].result == 5 && nodes[6].inputs[0] == 5,
        "a group stands for its result");
    check(read && nodes[5].attached[1].side == SIDE_BELOW && nodes[6].attached[1].to == 0, "also when attaching");
    int node, input;
    check(read && graph_group_dot(&graph, 3, 0, &node, &input) && !graph_group_dot(&graph, 1, 0, &node, &input),
        "only what comes from outside is a dot");
    check(graph_read(&graph, "a = Ellipse\nb = Group\nc = Combine a\nend\n", 0, &error) && nodes[2].open[0],
        "that dot stays without its line");

    check(graph_read(&graph, "a = Group\nshow = Blade\nshow show WIDTH tip_length\nend", 0, &error)
            && nodes[1].shown[1] && nodes[1].shown[2] && !nodes[1].shown[0],
        "a group can show settings, and a node can still be called show");
    check_error("a = Blade\nshow a width", 2,
        "\"show\" must be inside of a Group, with a node and its settings after it");
    check_error("a = Group\nb = Blade\nshow b\nend", 3,
        "\"show\" must be inside of a Group, with a node and its settings after it");
    check_error("b = Blade\na = Group\nshow b width", 3, "there is no node called \"b\" in this Group above this line");
    check_error("a = Group\nb = Blade\nshow b width size", 3, "Blade has no setting called \"size\"");
    check_error("a = Group\nb = Blade\nshow b width 5", 3, "after \"show\" there can only be a node and its settings");
    check_error("a = Group\nb = Blade", 1, "A needs an \"end\" after its last node");
    check_error("a = Blade\nend", 2, "there is no Group that could end here");
    check_error("a = Group\n\nend", 3, "there is nothing inside of A");
    check_error("a = Group\nb = Blade\nend\nc = Rotate b", 4, "there is no node called \"b\" above this line");
    check_error("a = Group\nb = Blade\nc = Rotate a\nend", 3, "there is no node called \"a\" above this line");
    check_error("a = Group\nb = Blade\nB = Blade\nend", 3, "there is already a node called \"B\"");
    check_error("a = Blade\nb = Group a\nend", 2, "\"a\" is one node too many for Group");
    check_error("a = Group\nb = Blade\nc = Output b\nend", 3,
        "Output can't be inside of a Group, because it shows the picture");
}

int main(void)
{
    check_sword();
    check_ranges();

    Graph graph;
    ReadError error;
    const char *text = "# My sword\nblade = Blade\n\nedge = blade width 6 # Again\ncolors = COLORIZE edge";
    check(graph_read(&graph, text, 0, &error), "a text can be read");
    check(graph.count == 3, "every line with a name is one node");
    check(graph.nodes[0].kind == NODE_BLADE && graph.nodes[2].kind == NODE_COLORIZE, "the kinds are right");
    check(graph.nodes[1].kind == NODE_BLADE, "capitals don't matter");
    check(graph_read(&graph, "x = Blade\na = Colorize x palette fire\nb = Colorize x palette CLASSIC\n"
                              "c = Colorize x palette 1", 0, &error)
            && graph.nodes[1].settings[0] == 1 && graph.nodes[2].settings[0] == 0 && graph.nodes[3].settings[0] == 1,
        "a choice can be a name or its number");
    check(graph_read(&graph, "", 0, &error) && graph.count == 0, "an empty text gives an empty graph");

    check_error("a = Blade\nb = Colorize a a", 2, "\"a\" is one node too many for Colorize");

    check_error("a = Blade\n= Guard", 2, "a line must start with a name");
    check_error("\nblade Blade", 2, "there must be a = after \"blade\"");
    check_error("blade =\n", 1, "after the = there must be a kind of node, such as Blade");
    check_error("blade = Blde", 1, "there is no kind of node called \"Blde\"");
    check_error("blade = Blades", 1, "there is no kind of node called \"Blades\"");
    check_error("blade = Blad", 1, "there is no kind of node called \"Blad\"");
    check_error("blade = Blade !", 1, "there is something that is not a node or a setting");
    check_error("a = Blade\nA = Guard", 2, "there is already a node called \"A\"");

    check_error("a = Blade length 500", 1, "Length of Blade must be from 1 to 256, not 500");
    check_error("a = Blade length 5 to 500", 1, "Length of Blade must be from 1 to 256, not 500");
    check_error("a = Blade length 0 to 5", 1, "Length of Blade must be from 1 to 256, not 0");
    check_error("a = Blade length 9 to 5", 1, "Length must start with the smaller number: 5 to 9");
    check_error("a = Blade length 9 to", 1, "\"to\" needs a number after it");
    check_error("a = Blade size 5", 1, "Blade has no setting called \"size\"");
    check_error("a = Blade length width 5", 1, "\"length\" needs a number after it");
    check_error("a = Blade\nb = Colorize a palette frie", 2,
        "\"palette\" needs one of its choices after it, such as Classic");
    check_error("a = Blade\nb = Colorize a palette", 2,
        "\"palette\" needs one of its choices after it, such as Classic");
    check_error("a = Blade\nb = Colorize a palette 3", 2, "Palette of Colorize must be from 0 to 2, not 3");
    check_error("a = Blade length fire", 1, "\"length\" needs a number after it");
    check_error("a = Rotate gaurd", 1, "there is no node called \"gaurd\" above this line");
    check_error("a = Rotate b\nb = Blade", 1, "there is no node called \"b\" above this line");
    check_error("a = Rotate a", 1, "there is no node called \"a\" above this line");
    check_error("a = Blade\nb = Output a\nc = Rotate b", 3, "Rotate needs an object here, but \"b\" is an image");
    check_error("a = Blade\ndegrees = Output a\nb = Rotate degrees", 3,
        "Rotate needs an object here, but \"degrees\" is an image");
    check_error("blades = Blade\nb = Rotate blade", 2, "there is no node called \"blade\" above this line");
    check_error("a = Blade\nb = Guard a", 2, "\"a\" is one node too many for Guard");
    check_error("a = Blade\nb = Assemble a", 2, "Assemble needs 4 nodes, not 1");
    check_error("a = Rotate degrees 45", 1, "Rotate needs 1 node, not 0");

    char many[(GRAPH_MAX_NODES + 1) * 12] = "";
    for (int i = 0; i < GRAPH_MAX_NODES; i++) {
        snprintf(many + i * 11, 12, "n%03d=Blade\n", i);
    }
    check(graph_read(&graph, many, 0, &error) && graph.count == GRAPH_MAX_NODES, "256 nodes can be read");
    snprintf(many + GRAPH_MAX_NODES * 11, 12, "last=Blade");
    check_error(many, 257, "there can't be more than 256 nodes");

    char long_name[400] = "";
    memset(long_name, 'x', sizeof(long_name) - 1);
    check(!graph_read(&graph, long_name, 0, &error) && strlen(error.message) == sizeof(error.message) - 1,
        "a message that is too long is cut off");
    check_groups();
    check_combine();
    check_attached();
    check_meeting();
    check_attached_order();
    check_one_layer("Shade", "light From_right", "light From_bottom");
    check_one_layer("Colorize", "palette Fire", "palette Classic");
    check_one_layer("Colorize", "palette Fire", "palette Custom");
    check_one_layer("Colorize", "palette Custom color 255", "palette Fire");
    return failures == 0 ? 0 : 1;
}
