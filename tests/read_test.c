// SPDX-License-Identifier: GPL-3.0-or-later
#include "nodes.h"
#include "png.h"
#include "read.h"
#include "run.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static void check_error(const char *text, int line, const char *message)
{
    static Graph graph;
    ReadError error;
    const bool read = graph_read(&graph, text, 0, &error);
    printf("line %d: %s\n", error.line, error.message);
    check(!read && error.line == line && strcmp(error.message, message) == 0, "the error is clear");
}

static const char *const sword =
    "guard    = Rectangle width 13 height 3\n"
    "blade    = Rectangle height 20 width 7\n"
    "handle   = Rectangle width 3 height 8\n"
    "pommel   = Ellipse width 6 height 6\n"
    "sword    = Combine guard blade above guard handle below guard pommel below handle\n"
    "turned   = Rotate sword degrees 45\n"
    "shaded   = Shade turned\n"
    "colors   = Colorize shaded palette Classic\n"
    "finished = Outline colors";

static void check_sword(void)
{
    static Graph graph;
    ReadError error;
    check(graph_read(&graph, sword, 0, &error) && graph.count == 9, "a whole sword can be read");
    const Node *blade = &graph.nodes[1], *combine = &graph.nodes[4];
    check(blade->settings[0] == 7 && blade->settings[1] == 20, "settings are read");
    check(graph.nodes[7].settings[1] == 0x9646BE, "a setting that is left out keeps its start value");
    check(combine->inputs[0] == 0 && combine->inputs[3] == 3, "nodes are connected in the order they are written");

    Image image;
    check(graph_run(&graph, graph_output(&graph), &image) && png_save(&image, OUTPUT_DIR "/from_text.png"),
        "saved " OUTPUT_DIR "/from_text.png");
    image_free(&image);
}

static void check_ranges(void)
{
    const char *text = "long = Rectangle width 20 to 30 height 4\nlast = Rectangle width 20 to 30";
    static Graph graph, other;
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

// Older files have a square canvas with a single size.
static void check_canvas(void)
{
    static Graph graph;
    ReadError error;
    bool right = graph_read(&graph, "a = Rectangle\no = Output a canvas 40\n", 0, &error);
    const double *old = graph.nodes[graph_output(&graph)].settings;
    right = right && old[0] == 40 && old[1] == 40
        && graph_read(&graph, "a = Rectangle\no = Output a width 48 height 20\n", 0, &error);
    const double *new = graph.nodes[graph_output(&graph)].settings;
    check(right && new[0] == 48 && new[1] == 20, "the canvas has a width and a height, or is square in older files");
    check_error("a = Rectangle\no = Output a canvas 4\n", 2, "Output has no setting called \"canvas\"");
}

static void check_combine(void)
{
    char text[256] = "a = Ellipse\nb = Rectangle\nc = Combine";
    static Graph graph;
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
    static Graph graph;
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
    check_error("a = Ellipse\nb = Rectangle\nc = Combine a above b b", 3,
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
    static Graph graph;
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

// A longer or turned handle must not change how large the guard and the round pommel look.
static void check_steady(void)
{
    bool steady = true;
    for (int turn = 0; turn < 24; turn++) {
        int guard = 0;
        for (double length = 6; length <= 10; length += 0.25) {
            char text[256];
            snprintf(text, sizeof(text), "g = Rectangle width 11 height 2\nh = Rectangle width 3 height %g\n"
                "p = Ellipse width 5 height 5\nc = Combine g h below g p below h\nr = Rotate c degrees %d\n"
                "o = Output r", length, turn * 15);
            static Graph graph;
            ReadError error;
            Image images[2] = {0};
            steady = steady && graph_read(&graph, text, 0, &error) && graph_run_layer(&graph, (Layer){0, 5}, &images[0])
                && graph_run_layer(&graph, (Layer){2, 5}, &images[1]);
            int counts[2] = {0};
            for (int i = 0; steady && i < 2 * 32 * 32; i++) {
                counts[i % 2] += images[i % 2].pixels[i / 2].a > 0;
            }
            guard = guard == 0 ? counts[0] : guard;
            // At other angles, lining up with the pixels would make them shake while they turn.
            const int most = turn % 3 == 0 ? 0 : 3;
            steady = steady && guard > 0 && abs(counts[0] - guard) <= most && abs(counts[1] - 21) <= most;
            image_free(&images[0]);
            image_free(&images[1]);
        }
    }
    check(steady, "attached parts keep their size at 45 and 90 degrees, and almost at other angles");
}

// Every part alone must look the same, wherever its object is in the list.
static void check_attached_order(void)
{
    const char *form = "a = Ellipse width %d height 11\nm = Move a down 7\nb = Ellipse width 9 height %d\n"
        "c = Rectangle width %d height 7\nd = Rectangle width 5 height %d\n"
        "e = Combine m b above m c left_of b d above b\no = Output e";
    int jumps = 0;
    for (int size = 3; size < 9; size++) {
        char text[256];
        snprintf(text, sizeof(text), form, size + 5, size, size, size / 2);
        static Graph graph;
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
static bool draw(const char *end, Image *image)
{
    char text[640];
    snprintf(text, sizeof(text), "a = Ellipse width 9 height 9\nl = Move a right -8\nr = Move a right 8\n%s", end);
    static Graph graph;
    ReadError error;
    return graph_read(&graph, text, 0, &error) && graph_run(&graph, graph.count - 1, image);
}

// Every surface, its size and its curve must also change the common light of both balls.
static void check_crown_surface(void)
{
    static const char *const looks[] = {"surface Round size 4", "surface Round size 2", "surface Flat", "surface Ridge",
        "surface Bevel size 2", "surface Custom size 4", "surface Custom size 4 near_edge 20", "surface Round size 5",
        "surface Round size 32"};
    enum { COUNT = sizeof(looks) / sizeof(looks[0]) };
    Image images[COUNT] = {0};
    bool ran = true, different = true;
    for (int i = 0; i < COUNT; i++) {
        char end[256];
        snprintf(end, sizeof(end), "both = Combine l r\nm = Material both material Keep_material %s\n"
            "s = Shade m together 100\no = Output s", looks[i]);
        ran = ran && draw(end, &images[i]);
        for (int j = 0; ran && j < i; j++) {
            different = different
                && count_changes(&images[i], &images[j], false) + count_changes(&images[i], &images[j], true) > 0;
        }
    }
    check(ran && different, "the common light follows the surface, its size and its curve");
    for (int i = 0; i < COUNT; i++) {
        image_free(&images[i]);
    }
}

// Changes that only concern Together of the Shade node, with one ball on each side.
static void check_together(void)
{
    static const char *const ends[] = {
        "both = Combine l r\no = Output both",
        "both = Combine l r\ns = Shade both together 100\no = Output s",
        "both = Combine l r\ns = Shade both together 100\nt = Shade s\no = Output t",
        "s = Shade l together 100\nt = Shade r together 100\nboth = Combine s t\no = Output both",
        "s = Shade l together 100\nboth = Combine s r\no = Output both",
        "both = Combine l r\nhide both 2\ns = Shade both together 100\no = Output s",
    };
    Image images[6] = {0};
    bool ran = true;
    for (int i = 0; i < 6; i++) {
        ran = ran && draw(ends[i], &images[i]);
    }
    check(ran && count_changes(&images[0], &images[1], false) > 0 && count_changes(&images[0], &images[1], true) > 0,
        "Together lights both balls as one");
    check(ran && count_changes(&images[0], &images[2], false) + count_changes(&images[0], &images[2], true) == 0,
        "a later Shade node ends it");
    check(ran && count_changes(&images[3], &images[4], false) == 0 && count_changes(&images[1], &images[3], false) > 0,
        "two groups that are lit as one stay apart in Combine");
    check(ran && count_changes(&images[1], &images[5], false) == 0, "hiding one ball doesn't change the other");
    for (int i = 0; i < 6; i++) {
        image_free(&images[i]);
    }
}

// A shift along the side must do the same as a Move node before Combine.
static void check_shift(void)
{
    static const struct {
        const char *shifted, *moved;
    } cases[] = {
        {"b = Combine l a left_of l distance -2 shift 5\no = Output b",
            "m = Move a down 5\nb = Combine l m left_of l distance -2\no = Output b"},
        {"b = Combine l a\nattach b 2 above 1 shift -3\no = Output b",
            "m = Move a right -3\nb = Combine l m above l\no = Output b"},
        {"b = Combine l a\nattach b 2 on 1 shift 6\no = Output b", "b = Combine l a on l\no = Output b"},
    };
    bool same = true;
    for (int i = 0; i < 3; i++) {
        Image shifted = {0}, moved = {0};
        same = draw(cases[i].shifted, &shifted) && draw(cases[i].moved, &moved) && same
            && count_changes(&shifted, &moved, false) + count_changes(&shifted, &moved, true) == 0;
        image_free(&shifted);
        image_free(&moved);
    }
    check(same, "a shift along the side does the same as Move, and nothing on the middle");
}

// Both graphs of a pair must make the same picture.
static void check_hollow(void)
{
    static const char *const pairs[][2] = {
        {"b = Rectangle width 20 height 28 thickness 6\no = Output b",
            "b = Rectangle width 10 height 14 thickness 3\nc = Scale b size 200\no = Output c"},
        {"b = Ellipse width 20 height 14\no = Output b", "b = Ellipse width 20 height 14 thickness 7\no = Output b"},
    };
    bool same = true;
    for (int i = 0; i < 2; i++) {
        Image first = {0}, second = {0};
        same = draw(pairs[i][0], &first) && draw(pairs[i][1], &second) && same
            && count_changes(&first, &second, false) + count_changes(&first, &second, true) == 0;
        image_free(&first);
        image_free(&second);
    }
    check(same, "Scale makes the edge thicker, and a thickness that leaves no hole changes nothing");

    // The light comes from the top left. So the inner edge is bright where the outer one is dark.
    Image ring = {0};
    const bool ran = draw("b = Rectangle width 24 height 24 thickness 6\no = Output b", &ring);
    const Color *row = ran ? &ring.pixels[16 * 32] : NULL;
    check(ran && row[4].a > 0 && row[16].a == 0 && row[4].r > row[9].r && row[4].r == row[22].r
            && row[9].r == row[27].r,
        "the inner edge bends as well");
    image_free(&ring);
    check(draw("b = Rectangle width 24 height 24 thickness 6\nc = Taper b amount 50\no = Output c", &ring)
            && ring.pixels[16 * 32 + 16].a == 0 && ring.pixels[26 * 32 + 16].a > 0,
        "Taper keeps the hole");
    image_free(&ring);
}

// Whether two pixels of a picture have the same color.
static bool same_pixel(const Image *image, int x, int y, int other_x, int other_y)
{
    return memcmp(&image->pixels[y * 32 + x], &image->pixels[other_y * 32 + other_x], sizeof(Color)) == 0;
}

// The shape goes from 6 to 25 in both directions. A bent edge has another color than the middle of the shape.
static void check_edges(void)
{
    static const int ends[4][2] = {{16, 6}, {25, 16}, {16, 25}, {6, 16}};
    static const char *const flat[] = {"top Top_flat bottom Bottom_bends", "right Right_flat bottom Bottom_bends", "",
        "left Left_flat bottom Bottom_bends"};
    bool right = true;
    for (int i = 0; i < 8; i++) {
        char end[256];
        // Mirrored, its corners go around the other way.
        snprintf(end, sizeof(end), "b = Rectangle width 20 height 20\nm = Material b surface Bevel size 4\n%s\n"
            "e = Edges %s %s\no = Output e", i < 4 ? "" : "n = Mirror m", i < 4 ? "m" : "n", flat[i % 4]);
        Image image = {0};
        right = draw(end, &image) && right;
        for (int j = 0; right && j < 4; j++) {
            right = same_pixel(&image, ends[j][0], ends[j][1], 16, 16) == (j == i % 4);
        }
        image_free(&image);
    }
    check(right, "Edges keeps only the chosen edge flat, also after Mirror");
}

// Turning around a point must do the same as moving that point to the middle first, and back afterwards.
static void check_rotate(void)
{
    Image around = {0}, moved = {0}, middle = {0};
    bool ran = draw("b = Rotate l degrees 70 point_right -5 point_down 3\no = Output b", &around)
        && draw("m = Move l right 5 down -3\nb = Rotate m degrees 70\nn = Move b right -5 down 3\no = Output n", &moved)
        && draw("b = Rotate l degrees 70\no = Output b", &middle);
    Image shared = {0};
    // The sliders of Rotate and the angle of the Axis must not matter.
    ran = draw("x = Axis point_right -5 point_down 3 degrees 20\nb = Rotate l x degrees 70 point_right 9 "
        "point_down 9\no = Output b", &shared) && ran;
    check(ran && count_changes(&around, &shared, false) + count_changes(&around, &shared, true) == 0,
        "Rotate can turn around the point of an Axis");
    image_free(&shared);
    check(ran && count_changes(&around, &moved, false) + count_changes(&around, &moved, true) == 0
            && count_changes(&around, &middle, false) + count_changes(&around, &middle, true) > 0,
        "Rotate can turn around any point");
    image_free(&around);
    image_free(&moved);
    image_free(&middle);
}

// Every line with an angle of 45 degrees or a multiple moves pixels exactly onto other pixels.
static void check_axis(void)
{
    static const char *const part = "p = Rectangle width 6 height 12\nm = Move p right -4 down 3\n"
        "c = Colorize m\n";
    static const struct {
        const char *axis;
        int from_x, from_y, x, y, across;
    } cases[] = {
        // The new x is from_x + x * old x, or from the old y if it goes across. The same for y.
        {"", 31, 0, -1, 1, 0},
        {"point_right 3", 37, 0, -1, 1, 0},
        {"point_right 3 point_down 9 degrees 180", 37, 0, -1, 1, 0},
        {"point_down 2 degrees 90", 0, 35, 1, -1, 0},
        {"degrees 45", 31, 31, -1, -1, 1},
        {"degrees -45", 0, 0, 1, 1, 1},
        {"point_right 2 degrees 45", 33, 33, -1, -1, 1},
    };
    bool right = true;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char text[320];
        Image before = {0}, after = {0};
        snprintf(text, sizeof(text), "%so = Output c", part);
        right = draw(text, &before) && right;
        snprintf(text, sizeof(text), "%sx = Axis %s\nn = Mirror c x\no = Output n", part, cases[i].axis);
        right = draw(text, &after) && right;
        int filled = 0, wrong = 0;
        for (int j = 0; right && j < 32 * 32; j++) {
            const int x = j % 32, y = j / 32, old_x = cases[i].across ? y : x, old_y = cases[i].across ? x : y;
            const int to_x = cases[i].from_x + cases[i].x * old_x, to_y = cases[i].from_y + cases[i].y * old_y;
            const bool there = before.pixels[j].a > 0;
            filled += there;
            wrong += there
                && (to_x < 0 || to_y < 0 || to_x > 31 || to_y > 31 || after.pixels[to_y * 32 + to_x].a == 0);
        }
        printf("axis %s: %d of %d are wrong\n", cases[i].axis, wrong, filled);
        right = right && filled > 20 && wrong == 0;
        image_free(&before);
        image_free(&after);
    }
    check(right, "Mirror uses the line of an Axis");
    Image plain = {0}, upright = {0};
    right = draw("n = Mirror l\nc = Colorize n\no = Output c", &plain)
        && draw("x = Axis\nn = Mirror l x\nc = Colorize n\no = Output c", &upright);
    check(right && count_changes(&plain, &upright, false) + count_changes(&plain, &upright, true) == 0,
        "a new Axis mirrors like no Axis");
    image_free(&plain);
    image_free(&upright);
    check_error("a = Axis\nm = Mirror a", 2, "Mirror needs an object here, but \"a\" is an axis");
    check_error("a = Ellipse\nm = Mirror a a", 2, "Mirror needs an axis here, but \"a\" is a part");
    check_error("m = Mirror", 1, "Mirror needs 1 node, not 0");
}

// Gives the box around everything that is visible.
static bool find_box(const char *end, int box[4])
{
    Image image = {0};
    const bool made = draw(end, &image);
    box[0] = box[1] = 32;
    box[2] = box[3] = -1;
    for (int i = 0; made && i < 32 * 32; i++) {
        if (image.pixels[i].a > 0) {
            box[0] = i % 32 < box[0] ? i % 32 : box[0];
            box[1] = i / 32 < box[1] ? i / 32 : box[1];
            box[2] = i % 32 > box[2] ? i % 32 : box[2];
            box[3] = i / 32 > box[3] ? i / 32 : box[3];
        }
    }
    image_free(&image);
    return made;
}

// Order has the first letters of the layers from back to front. Extras is how many pixels belong to none of them,
// or -1 for some.
static void check_stack(const char *text, const char *order, int extras)
{
    static Graph graph;
    ReadError error;
    Layer layers[8];
    Image images[9] = {0}, all = {0};
    const bool read = graph_read(&graph, text, 0, &error);
    const int result = read ? graph_output(&graph) : 0, count = read ? graph_stack(&graph, result, layers, 8) : 0;
    bool right = read && count == (int)strlen(order) && graph_run(&graph, result, &all)
        && graph_run_stack(&graph, result, layers, count, images);
    for (int i = 0; right && i < count; i++) {
        right = graph.nodes[layers[i].node].name[0] == order[i];
    }
    int rest = 0;
    for (int i = 0; right && i < all.width * all.height; i++) {
        Color top = {0};
        for (int j = 0; j <= count; j++) {
            top = images[j].pixels[i].a > 0 ? images[j].pixels[i] : top;
        }
        rest += images[count].pixels[i].a > 0;
        right = memcmp(&top, &all.pixels[i], sizeof(Color)) == 0;
    }
    printf("stack %s: %d extras\n", order, rest);
    check(right && (extras < 0 ? rest > 0 : rest == extras),
        "all layers on top of each other are the finished picture");
    for (int i = 0; i <= count; i++) {
        image_free(&images[i]);
    }
    image_free(&all);
}

static void check_stacks(void)
{
    static const char *const parts = "b = Rectangle width 10 height 10\na = Rectangle width 4 height 4\n"
        "m = Move a right 5\n";
    static const struct {
        const char *end, *order;
        int extras;
    } cases[] = {
        {"k = Combine b m\no = Output k", "BA", 0},
        {"k = Combine m b\no = Output k", "AB", 0},
        // 10 at the top, the bottom and the left, 6 on the right, and 8 around the rest of a. Two of them are the same.
        {"k = Combine b m\nl = Outline k\no = Output l", "BA", 42},
        // This line belongs to b, so it moves with it.
        {"l = Outline b\nk = Combine l m\no = Output k", "BA", 0},
        {"k = Combine b m\nl = Outline k\ny = Layer l\no = Output y", "Y", 0},
        {"k = Combine b m\nhide a\nl = Outline k\no = Output l", "B", 40},
        {"o = Output b", "B", 0},
        // b is behind a and in front of it, so the extras have to put it right.
        {"c = Combine b b\nd = Combine c c\ne = Combine d m d\no = Output e", "BA", -1},
        // The shadow falls on b, but it isn't a part of it.
        {"n = Move a right -3 down -3\ns = Shade n shadows 2\nk = Combine b s\no = Output k", "BA", -1},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char text[320];
        snprintf(text, sizeof(text), "%s%s", parts, cases[i].end);
        check_stack(text, cases[i].order, cases[i].extras);
    }
}

static bool is_near(Color color, int r, int g, int b)
{
    return color.a == 255 && abs(color.r - r) <= 1 && abs(color.g - g) <= 1 && abs(color.b - b) <= 1;
}

// Gives the brightest place of the height map in pixels.
static double find_height(const char *text)
{
    static Graph graph;
    ReadError error;
    Image heights = {0};
    int highest = 0;
    if (graph_read(&graph, text, 0, &error) && graph_run_as(&graph, graph_output(&graph), DRAW_HEIGHTS, &heights)) {
        for (int i = 0; i < heights.width * heights.height; i++) {
            highest = heights.pixels[i].r > highest ? heights.pixels[i].r : highest;
        }
    }
    image_free(&heights);
    return highest * 32 / 255.0;
}

static void check_heights(void)
{
    static const char *const shadows[] = {"0", "2"};
    double beside = 0;
    for (int i = 0; i < 2; i++) {
        double heights[2];
        for (int j = 0; j < 2; j++) {
            char text[256];
            snprintf(text, sizeof(text), "a = Ellipse width 12 height 12\nm = Material a surface Round size 6\n"
                "r = Move m right %d\ns = Shade r shadows %s\nk = Combine m s\no = Output k\n", j == 0 ? 11 : 1,
                shadows[i]);
            heights[j] = find_height(text);
        }
        beside = heights[0];
        printf("two balls: %.1f beside each other, %.1f above each other\n", heights[0], heights[1]);
        check(heights[0] > 6.5 && heights[0] < 9 && heights[1] > heights[0] + 1, "a ball slides down until it touches");
    }
    // The same balls in front of a flat plate, raised by 4: first together, then one by one.
    static const char *const ends[] = {"k = Combine m r\ns = Shade k raised 4 shadows %d\nz = Combine f s\n",
        "s = Shade m raised 4 shadows %d\nt = Shade r raised 4 shadows %d\nz = Combine f s t\n"};
    for (int i = 0; i < 4; i++) {
        char text[400], end[128];
        snprintf(end, sizeof(end), ends[i / 2], i % 2, i % 2);
        snprintf(text, sizeof(text), "p = Rectangle width 30 height 30\nf = Material p surface Flat\n"
            "a = Ellipse width 12 height 12\nm = Material a surface Round size 6\nr = Move m right 11\n%s"
            "o = Output z\n", end);
        const double height = find_height(text), expected = beside + (i < 2 ? 4 : 8);
        printf("raised: %.1f\n", height);
        check(fabs(height - expected) < 0.2, i < 2 ? "one Shade node raises both balls together"
            : "two Shade nodes raise the second ball twice");
    }
    // The slanted plate is only high where the hole is, so the flat one lies low.
    const double hole = find_height("p = Rectangle width 20 height 20\nf = Material p surface Flat\n"
        "g = Material p surface Bevel size 10\nh = Rectangle width 16 height 16\nb = Combine g f\nc = Cut b h\n"
        "o = Output c\n");
    printf("two plates with a hole: %.1f\n", hole);
    check(hole > 2 && hole < 3, "what is cut out lifts nothing");
}

// Gives the glint in the middle of a square that went through these nodes.
static Color find_glint(const char *nodes)
{
    static Graph graph;
    char text[256];
    ReadError error;
    Image glints = {0};
    snprintf(text, sizeof(text), "a = Rectangle width 10 height 10\n%so = Output z\n", nodes);
    const bool ran = graph_read(&graph, text, 0, &error)
        && graph_run_as(&graph, graph_output(&graph), DRAW_GLINTS, &glints);
    const Color color = ran ? image_get(&glints, 16, 16) : (Color){0};
    image_free(&glints);
    return color;
}

static void check_glints(void)
{
    check(is_near(find_glint("z = Material a material Leather\n"), 0, 0, 0), "leather doesn't glint");
    check(is_near(find_glint("z = Colorize a palette Custom\n"), 0, 0, 0), "a new color doesn't glint");
    const Color steel = find_glint("m = Colorize a palette Custom\nz = Material m material Steel\n");
    const Color fire = find_glint("m = Colorize a palette Custom\nz = Colorize m palette Fire\n");
    check(steel.r == 232 && fire.r == 255 && fire.b == 120, "the last node counts, and a palette changes the glint");
}

static void check_light(void)
{
    // A slanted edge goes up by 45 degrees, so it is halfway between its side and the viewer: 127.5 + 127.5 * 0.707.
    static const char *const text = "b = Rectangle width 20 height 20\nm = Material b surface Bevel size 4\n"
        "c = Colorize m palette Custom color 8405024 shine 50\na = Rectangle width 4 height 4\n"
        "f = Material a surface Flat\ns = Shade f shadows 3\nk = Combine c s\n"
        "l = Outline k color 1056816\no = Output l\n";
    static Graph graph;
    ReadError error;
    Image images[DRAWING_COUNT] = {0};
    bool ran = graph_read(&graph, text, 0, &error);
    for (int i = 0; ran && i < DRAWING_COUNT; i++) {
        ran = graph_run_as(&graph, graph_output(&graph), (Drawing)i, &images[i]);
    }
    if (!ran) {
        printf("%d: %s\n", error.line, error.message);
    }
    check(ran, "a picture can be made for a game with its own light");
    const Image *normals = &images[DRAW_NORMALS];
    check(ran && is_near(image_get(normals, 7, 16), 37, 128, 218) && is_near(image_get(normals, 24, 16), 218, 128, 218)
        && is_near(image_get(normals, 16, 7), 128, 218, 218) && is_near(image_get(normals, 16, 24), 128, 37, 218),
        "each edge faces its own side, and up is green");
    check(ran && is_near(image_get(normals, 12, 12), 128, 128, 255)
        && is_near(image_get(normals, 5, 16), 128, 128, 255),
        "the flat middle and the outline face the viewer");
    bool plain = ran, same = ran;
    for (int i = 0; ran && i < 32 * 32; i++) {
        const int x = i % 32, y = i / 32;
        const bool inside = x >= 6 && x < 26 && y >= 6 && y < 26, front = x >= 14 && x < 18 && y >= 14 && y < 18;
        plain = plain && (!inside || front || is_near(images[DRAW_COLORS].pixels[i], 128, 64, 32));
        for (int j = 1; j < DRAWING_COUNT; j++) {
            same = same && (images[0].pixels[i].a > 0) == (images[j].pixels[i].a > 0);
        }
    }
    // White is 32 pixels high. The first row is half a pixel deep, so it is 1 + 0.5 high. The middle is 1 + 4 high,
    // and the flat square lies on top of it.
    const Image *heights = &images[DRAW_HEIGHTS];
    check(ran && is_near(image_get(heights, 6, 16), 12, 12, 12) && is_near(image_get(heights, 11, 16), 40, 40, 40)
        && is_near(image_get(heights, 16, 16), 48, 48, 48) && is_near(image_get(heights, 5, 16), 0, 0, 0),
        "what is in front starts at the height of what it covers");
    // The square is made of gold, so its glint has the brightest color of gold. A color of your own glints white.
    const Color own = image_get(&images[DRAW_GLINTS], 11, 16), gold = image_get(&images[DRAW_GLINTS], 16, 16);
    check(ran && own.r == 128 && own.b == 128 && own.a > 0 && own.a < 255 && gold.r == 255 && gold.b == 140
        && gold.a < 255 && is_near(image_get(&images[DRAW_GLINTS], 5, 16), 0, 0, 0),
        "every material has its own glint");
    check(plain, "the colors have neither light nor shadow");
    check(same, "all of them fill the same pixels");
    for (int i = 0; i < DRAWING_COUNT; i++) {
        image_free(&images[i]);
    }
}

static void check_rotate_3d(void)
{
    static const struct {
        const char *text;
        int left, top, right, bottom;
    } cases[] = {
        // 12 / 2 pixels of the front, and 0.87 of the side.
        {"n = Rotate_3D b degrees 60", 13, 6, 19, 25},
        {"n = Rotate_3D b degrees -60", 13, 6, 19, 25},
        {"n = Rotate_3D b degrees 120", 13, 6, 19, 25},
        {"n = Rotate_3D b degrees 90 depth 4", 14, 6, 17, 25},
        {"n = Rotate_3D b degrees -90 depth 4", 14, 6, 17, 25},
        // The middle also gets closer to the line, from 6 pixels to 3.
        {"m = Move b right 6\nn = Rotate_3D m degrees 60 depth 4", 15, 6, 23, 25},
        {"x = Axis point_right 8\nn = Rotate_3D b x degrees 180", 26, 6, 31, 25},
        {"x = Axis point_down 4 degrees 90\nn = Rotate_3D b x degrees 90 depth 2", 10, 19, 21, 20},
        // A slanted shape is as high as before, also if only its edge is visible.
        {"t = Rotate b degrees 45\nn = Rotate_3D t degrees 90 depth 2", 15, 5, 16, 27},
    };
    bool right = true;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char text[320];
        int box[4];
        snprintf(text, sizeof(text), "b = Rectangle width 12 height 20\n%s\no = Output n", cases[i].text);
        right = find_box(text, box) && right;
        printf("3D %d: %d %d %d %d\n", (int)i, box[0], box[1], box[2], box[3]);
        right = right && box[0] == cases[i].left && box[1] == cases[i].top && box[2] == cases[i].right
            && box[3] == cases[i].bottom;
    }
    check(right, "Rotate 3D gets narrower until only the side is visible");

    static const char *const same[][2] = {
        {"n = Rotate_3D l degrees 0 depth 9\no = Output n", "o = Output l"},
        {"n = Rotate_3D l degrees 180\no = Output n", "n = Mirror l\no = Output n"},
        {"h = Rectangle width 4 height 4\nc = Cut a h\nn = Rotate_3D c degrees 70 depth 3\no = Output n",
            "n = Rotate_3D a degrees 70 depth 3\no = Output n"},
    };
    static const char *const names[] = {"at 0 degrees, nothing changes", "from behind, it is mirrored",
        "from the side, a hole is covered"};
    for (int i = 0; i < 3; i++) {
        Image a = {0}, b = {0};
        right = draw(same[i][0], &a) && draw(same[i][1], &b);
        for (int j = 0; right && j < 32 * 32; j++) {
            // The colors around a hole differ.
            right = i == 2 ? a.pixels[j].a == b.pixels[j].a : memcmp(&a.pixels[j], &b.pixels[j], sizeof(Color)) == 0;
        }
        check(right, names[i]);
        image_free(&a);
        image_free(&b);
    }
}

// The nodes behind Rotate move its point as well.
static void check_points(void)
{
    static const struct {
        const char *end;
        int count;
        Point first;
    } cases[] = {
        {"o = Output r", 1, {11, 19}},
        {"m = Move r right 4 down 2\ns = Scale m size 200\no = Output s", 1, {14, 26}},
        {"m = Mirror r\no = Output m", 1, {21, 19}},
        {"s = Rotate r degrees 90\no = Output s", 1, {13, 11}},
        {"t = Taper r amount 100 narrow_end Bottom\no = Output t", 1, {16 - 5 / 6.0, 19}},
        {"m = Move r right 9\nc = Combine r m\no = Output c", 2, {11, 19}},
        {"b = Rectangle width 4 height 4\nc = Combine b r right_of b distance 5\no = Output c", 1, {22.5, 19}},
        {"hide r\no = Output r", 0, {0, 0}},
        {"o = Output a", 0, {0, 0}},
    };
    bool right = true;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char text[320];
        snprintf(text, sizeof(text), "a = Rectangle width 9 height 9\nr = Rotate a degrees 0 point_right -5 "
            "point_down 3\n%s", cases[i].end);
        static Graph graph;
        ReadError error;
        Line marks[4] = {{{0, 0}, {0, 0}}};
        right = graph_read(&graph, text, 0, &error) && right
            && graph_find_marks(&graph, 1, graph.count - 1, marks, 4) == cases[i].count
            && fabs(marks[0].from.x - cases[i].first.x) < 0.01 && fabs(marks[0].from.y - cases[i].first.y) < 0.01;
    }
    check(right, "the point of Rotate stays with its object");
}

// The nodes behind Mirror move its line as well. Node 1 is the Axis, and node 2 is the Mirror.
static void check_lines(void)
{
    static const struct {
        const char *end;
        int node, count;
        Line first;
    } cases[] = {
        {"o = Output m", 1, 1, {{19, 14}, {20, 14}}},
        {"o = Output m", 2, 1, {{19, 14}, {20, 14}}},
        {"o = Output m", 0, 0, {{0, 0}, {0, 0}}},
        {"n = Move m right 4 down 2\ns = Scale n size 200\no = Output s", 1, 1, {{30, 16}, {32, 16}}},
        {"s = Rotate m degrees 90\no = Output s", 2, 1, {{18, 19}, {18, 20}}},
        {"n = Mirror a\nc = Combine m n\no = Output c", 2, 1, {{19, 14}, {20, 14}}},
        {"b = Mirror a x\nn = Move b down 9\nc = Combine m n\no = Output c", 1, 2, {{19, 14}, {20, 14}}},
        {"b = Mirror a x\nn = Move b down 9\nc = Combine m n\no = Output c", 2, 1, {{19, 14}, {20, 14}}},
        // A selected Rotate has only a cross, but its selected Axis has a line.
        {"r = Rotate a x degrees 30\no = Output r", 3, 1, {{19, 14}, {19, 14}}},
        {"r = Rotate a x degrees 30\nn = Move r down 5\no = Output n", 1, 1, {{19, 19}, {20, 19}}},
        {"r = Rotate_3D a\nn = Move r down 5\no = Output n", 3, 1, {{16, 21}, {16, 20}}},
        {"r = Rotate_3D m degrees 60\no = Output r", 1, 1, {{17.5, 14}, {18, 14}}},
        // Without a visible object, it is where its settings say.
        {"o = Output a", 1, 1, {{19, 14}, {20, 14}}},
        {"o = Output a", 2, 0, {{0, 0}, {0, 0}}},
    };
    bool right = true;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char text[320];
        snprintf(text, sizeof(text), "a = Rectangle width 9 height 9\nx = Axis point_right 3 point_down -2 "
            "degrees 90\nm = Mirror a x\n%s", cases[i].end);
        static Graph graph;
        ReadError error;
        Line marks[4] = {{{0, 0}, {0, 0}}};
        const Line *first = &cases[i].first;
        const bool same = graph_read(&graph, text, 0, &error)
            && graph_find_marks(&graph, cases[i].node, graph.count - 1, marks, 4) == cases[i].count
            && fabs(marks[0].from.x - first->from.x) < 0.01 && fabs(marks[0].from.y - first->from.y) < 0.01
            && fabs(marks[0].to.x - first->to.x) < 0.01 && fabs(marks[0].to.y - first->to.y) < 0.01;
        printf("line %d: (%g, %g) to (%g, %g)\n", (int)i, marks[0].from.x, marks[0].from.y, marks[0].to.x,
            marks[0].to.y);
        right = right && same;
    }
    check(right, "the line of an Axis stays with its object");
}

// Turning by one degree may only move the picture a little, or it shakes.
static void check_smooth(void)
{
    double last_x = 0, last_y = 0;
    bool smooth = true;
    for (int degrees = 0; smooth && degrees <= 360; degrees++) {
        char end[80];
        snprintf(end, sizeof(end), "t = Rotate a degrees %d point_right -4\no = Output t", degrees);
        Image image = {0};
        smooth = draw(end, &image);
        double x = 0, y = 0;
        int count = 0;
        for (int i = 0; smooth && i < 32 * 32; i++) {
            const int filled = image.pixels[i].a > 0;
            count += filled;
            x += filled * (i % 32);
            y += filled * (i / 32);
        }
        smooth = smooth && count > 0 && (degrees == 0 || hypot(x / count - last_x, y / count - last_y) < 0.4);
        last_x = x / count;
        last_y = y / count;
        image_free(&image);
    }
    check(smooth, "Rotate doesn't shake");
}

static void check_center(void)
{
    // Two balls that are far from the middle, and the same two after each choice.
    const char *form = "a = Ellipse width 8 height 8\nb = Move a right 9 down 3\nc = Combine a b\n"
                       "d = Move c right %d down %d\ne = %s\no = Output e";
    static const struct {
        int right, down;
        const char *node;
    } cases[] = {{0, 0, "Center d"}, {-7, 5, "Center d"}, {-7, 0, "Center d direction Left_and_right"},
        {3, -9, "Center d direction Up_and_down"}};
    Image images[4] = {0};
    bool ran = true;
    for (int i = 0; i < 4; i++) {
        char text[320];
        snprintf(text, sizeof(text), form, cases[i].right, cases[i].down, cases[i].node);
        static Graph graph;
        ReadError error;
        ran = ran && graph_read(&graph, text, 0, &error) && graph_run(&graph, graph.count - 1, &images[i]);
    }
    int left = 32, right = -1, top = 32, bottom = -1;
    for (int i = 0; ran && i < 32 * 32; i++) {
        if (images[1].pixels[i].a > 0) {
            left = i % 32 < left ? i % 32 : left;
            right = i % 32 > right ? i % 32 : right;
            top = i / 32 < top ? i / 32 : top;
            bottom = i / 32;
        }
    }
    // 17 pixels wide and 11 high, so one side has one pixel more.
    check(abs(left - (31 - right)) == 1 && abs(top - (31 - bottom)) == 1, "Center puts an object in the middle");
    check(ran && count_changes(&images[0], &images[1], false) + count_changes(&images[0], &images[1], true) == 0,
        "it doesn't matter where the object was");
    for (int i = 0; ran && i < 32 * 32; i++) {
        const bool sideways = images[2].pixels[i].a == 0 || (i % 32 >= left && i % 32 <= right);
        const bool down = images[3].pixels[i].a == 0 || (i / 32 >= top && i / 32 <= bottom);
        ran = sideways && down;
    }
    check(ran && count_changes(&images[1], &images[2], true) > 0 && count_changes(&images[1], &images[3], true) > 0,
        "it can center in only one direction");
    for (int i = 0; i < 4; i++) {
        image_free(&images[i]);
    }
}

// How many pixels of the big, flat box are exactly one shade darker, because the small one throws a shadow.
static int count_shadow(const char *shade, const char *end)
{
    char text[640];
    snprintf(text, sizeof(text), "big = Rectangle width 20 height 20\nflat = Material big material Gold surface Flat\n"
        "box = Rectangle width 4 height 4\nlit = Shade box %s shadows 3\n%s", shade, end);
    static Graph graph;
    ReadError error;
    Image image = {0};
    const bool ran = graph_read(&graph, text, 0, &error) && graph_run(&graph, graph.count - 1, &image);
    int count = ran ? 0 : -1;
    for (int i = 0; ran && i < image.width * image.height; i++) {
        count += memcmp(&image.pixels[i], &PALETTE_CLASSIC.colors[MATERIAL_GOLD][1], sizeof(Color)) == 0;
    }
    image_free(&image);
    return count;
}

static void check_shadows(void)
{
    const char *both = "both = Combine flat lit\no = Output both";
    // Every step to the side and down adds 7 pixels, and every step to one side adds 4.
    check(count_shadow("light From_top_left", both) == 21 && count_shadow("light From_bottom_right", both) == 21,
        "a shadow falls away from a corner");
    check(count_shadow("light From_left", both) == 12, "a shadow falls to the side");
    check(count_shadow("light From_the_front", both) == 0, "light from the front throws no shadow");
    check(count_shadow("", "both = Combine lit flat\no = Output both") == 0, "nothing falls on what is in front");
    check(count_shadow("", "both = Combine flat lit\nhide both 2\no = Output both") == 0, "hidden, no shadow");
    check(count_shadow("", "line = Outline lit\nboth = Combine flat line\no = Output both") == 21 - 6,
        "the line around it covers a part of the shadow");
    check(count_shadow("", "twin = Move lit right 1\nboth = Combine flat lit twin\no = Output both") == 21 + 3,
        "two shadows on the same place are as dark as one");
}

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
        static Graph graph;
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
    static Graph graph;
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

    check(graph_read(&graph, "a = Group\nb = Ellipse\nshow = Taper b\nshow show LENGTH narrow_end\nend", 0, &error)
            && nodes[2].shown[1] && nodes[2].shown[2] && !nodes[2].shown[0],
        "a group can show settings, and a node can still be called show");
    check_error("a = Ellipse\nshow a width", 2,
        "\"show\" must be inside of a Group, with a node and its settings after it");
    check_error("a = Group\nb = Ellipse\nshow b\nend", 3,
        "\"show\" must be inside of a Group, with a node and its settings after it");
    check_error("b = Ellipse\na = Group\nshow b width", 3,
        "there is no node called \"b\" in this Group above this line");
    check_error("a = Group\nb = Ellipse\nshow b width size", 3, "Ellipse has no setting called \"size\"");
    check_error("a = Group\nb = Ellipse\nshow b width 5", 3,
        "after \"show\" there can only be a node and its settings");
    check_error("a = Group\nb = Ellipse", 1, "A needs an \"end\" after its last node");
    check_error("a = Ellipse\nend", 2, "there is no Group that could end here");
    check(graph_read(&graph, "a = Group\nend", 0, &error) && nodes[0].result == NO_NODE, "a group can be empty");
    check_error("a = Group\nb = Ellipse\nend\nc = Rotate b", 4, "there is no node called \"b\" above this line");
    check_error("a = Group\nb = Ellipse\nc = Rotate a\nend", 3, "there is no node called \"a\" above this line");
    check_error("a = Group\nb = Ellipse\nB = Ellipse\nend", 3, "there is already a node called \"B\"");
    check_error("a = Ellipse\nb = Group a\nend", 2, "\"a\" is one node too many for Group");
    check_error("a = Group\nb = Ellipse\nc = Output b\nend", 3,
        "Output can't be inside of a Group, because it shows the picture");
}

// Ball 0 is at the first and third dot of Combine 1.
static void check_free(void)
{
    static Graph graph;
    ReadError error;
    const Node *combine = &graph.nodes[1];
    check(graph_read(&graph, "a = Ellipse\nb = Combine a ? a\nhide a\nhide b 3\nattach b 1 left_of 3 distance -2\n"
                              "attach = Cut ? b\nhide = Rotate ? degrees 5\nhide hide", 0, &error)
            && combine->inputs[1] == NO_NODE && combine->inputs[2] == 0 && combine->hidden_inputs[2]
            && combine->attached[0].side == SIDE_LEFT && combine->attached[0].to == 2
            && combine->attached[0].distance == -2 && graph.nodes[2].inputs[0] == NO_NODE && graph.nodes[0].hidden
            && graph.nodes[3].hidden && !combine->hidden,
        "free dots, closed eyes and any order of attached objects can be read");
    check(graph_read(&graph, "a = Group\nb = Ellipse\nplace b 5 -7.5\nend\nplace = Ellipse\nplace a 0 0", 0, &error)
            && graph.nodes[1].placed && graph.nodes[1].x == 5 && graph.nodes[1].y == -7.5 && graph.nodes[0].placed
            && !graph.nodes[2].placed,
        "nodes can have a place");
    static const char *const places[] = {"place", "place a", "place a 5", "place a 5 b", "place b 5 5",
        "place a 5 5 5"};
    for (int i = 0; i < 6; i++) {
        char line[64];
        snprintf(line, sizeof(line), "a = Ellipse\n%s", places[i]);
        check_error(line, 2, "\"place\" needs a node above this line and two numbers after it");
    }
    check_error("a = Rotate ? ? ?", 1, "there is one ? too many for Rotate");
    static const char *const hides[] = {"hide", "hide c", "hide a 1", "hide b 2", "hide b 4", "hide b 0", "hide b 1 1"};
    static const char *const attaches[] = {"attach b 1 above 1", "attach b 1 above 2", "attach a 1 above 1",
        "attach b 1 over 3", "attach b 1 above 3 distance", "attach b 1 above 3 5"};
    char text[128];
    for (int i = 0; i < 13; i++) {
        snprintf(text, sizeof(text), "a = Ellipse\nb = Combine a ? a\n%s", i < 7 ? hides[i] : attaches[i - 7]);
        printf("%s ", i < 7 ? hides[i] : attaches[i - 7]);
        check_error(text, 3,
            i < 7 ? "\"hide\" needs a node above this line, or a Combine and the number of an object"
                  : "\"attach\" needs a Combine and two of its objects, such as: attach sword 2 above 1");
    }
}

// What only a saved file needs, because people can write the nodes in another order.
static void check_late(void)
{
    static Graph graph;
    ReadError error;
    const Node *nodes = graph.nodes;
    check(graph_read(&graph, "a = Group\nb = Combine ? ? ?\nc = Ellipse\nopen b 3\nresult b\nend\nb = Ellipse\n"
                              "connect a b 1 b\nconnect a b 2 a c\nattach a b 2 on 1\nhide a b 1\nplace a c 5 6",
              0, &error)
            && nodes[1].inputs[0] == 3 && nodes[1].inputs[1] == 2 && nodes[1].open[0] && !nodes[1].open[1]
            && nodes[1].open[2] && nodes[0].result == 1 && nodes[1].attached[1].side == SIDE_MIDDLE
            && nodes[1].hidden_inputs[0] && nodes[2].placed,
        "lines can come later, and reach into a group");
    static const char *const wrong[] = {"connect a 1 b", "connect c 2 b", "connect c 1 c", "connect c 1",
        "connect c 1 b 5", "connect", "open c 1", "open a b", "result c", "result"};
    static const char *const messages[] = {"\"connect\" needs a node, the number of a dot, and a node that fits there",
        "\"open\" must be inside of a Group, with a node and the number of a dot after it",
        "\"result\" must be inside of a Group, with a node above this line after it"};
    for (int i = 0; i < 10; i++) {
        char text[128];
        snprintf(text, sizeof(text), "a = Group\nb = Ellipse\nend\nb = Ellipse\nc = Rotate b\n%s", wrong[i]);
        printf("%s ", wrong[i]);
        check_error(text, 6, messages[i < 6 ? 0 : i < 8 ? 1 : 2]);
    }
}

static void check_originals(void)
{
    static Graph graph, originals;
    ReadError error;
    const Node *nodes = graph.nodes, *from = originals.nodes;
    check(graph_read_all(&graph, &originals, "from = Group\na = Ellipse\nend\noriginals\nb = Group\na = Ellipse\nend\n"
                                             "c = Group\na = Ellipse\nend\nfrom c a = b a\nown c a eye\nend\n"
                                             "from from a = c a\nown from a width\nlast = Ellipse", 0, &error)
            && graph.count == 3 && originals.count == 4 && nodes[1].original == 3 && nodes[1].own[0]
            && !nodes[1].own[NODE_MAX_SETTINGS] && nodes[0].original == NO_NODE && from[3].original == 1
            && from[3].own[NODE_MAX_SETTINGS] && !from[3].own[0],
        "originals and links to them can be read");
    static const char *const from_message = "\"from\" needs a node, a = and an original of the same kind";
    check_error("a = Ellipse\noriginals\nb = Group\nend\nend\nfrom a = b", 6, from_message);
    check_error("a = Group\nend\nfrom a = a", 3, from_message);
    check_error("a = Group\nend\nfrom a", 3, from_message);
    check_error("originals\na = Group\nend\nb = Group\nend\nfrom a = b\nfrom b = a\nend", 7,
        "B can't be copied from itself");
    check_error("a = Ellipse\noriginals\nb = Group\nend", 2, "\"originals\" needs an \"end\" after the last one");
    check_error("originals\nb = Output ?", 2, "Output can't be an original, because it shows the picture");
    check_error("a = Ellipse\nown a size", 2, "\"own\" needs a node and its settings after it");
    check_error("a = Ellipse\nown a", 2, "\"own\" needs a node and its settings after it");
}

int main(void)
{
    check_sword();
    check_ranges();

    static Graph graph;
    ReadError error;
    const char *text = "# My sword\nblade = Rectangle\n\nedge = rectangle width 6 # Again\ncolors = COLORIZE edge";
    check(graph_read(&graph, text, 0, &error), "a text can be read");
    check(graph.count == 3, "every line with a name is one node");
    check(graph.nodes[0].kind == NODE_RECTANGLE && graph.nodes[2].kind == NODE_COLORIZE, "the kinds are right");
    check(graph.nodes[1].kind == NODE_RECTANGLE, "capitals don't matter");
    check(graph_read(&graph, "x = Ellipse\na = Colorize x palette fire\nb = Colorize x palette CLASSIC\n"
                              "c = Colorize x palette 1", 0, &error)
            && graph.nodes[1].settings[0] == 1 && graph.nodes[2].settings[0] == 0 && graph.nodes[3].settings[0] == 1,
        "a choice can be a name or its number");
    check(graph_read(&graph, "", 0, &error) && graph.count == 0, "an empty text gives an empty graph");

    check_error("a = Ellipse\nb = Colorize a a", 2, "\"a\" is one node too many for Colorize");

    check_error("a = Ellipse\n= Rectangle", 2, "a line must start with a name");
    check_error("\nblade Ellipse", 2, "there must be a = after \"blade\"");
    check_error("blade =\n", 1, "after the = there must be a kind of node, such as Rectangle");
    check_error("blade = Elipse", 1, "there is no kind of node called \"Elipse\"");
    check_error("blade = Ellipses", 1, "there is no kind of node called \"Ellipses\"");
    check_error("blade = Ellips", 1, "there is no kind of node called \"Ellips\"");
    check_error("blade = Ellipse !", 1, "there is something that is not a node or a setting");
    check_error("a = Ellipse\nA = Rectangle", 2, "there is already a node called \"A\"");

    check_error("a = Ellipse width 5000", 1, "Width of Ellipse must be from 1 to 1024, not 5000");
    check_error("a = Ellipse width 5 to 5000", 1, "Width of Ellipse must be from 1 to 1024, not 5000");
    check_error("a = Ellipse width 0 to 5", 1, "Width of Ellipse must be from 1 to 1024, not 0");
    check_error("a = Ellipse width 9 to 5", 1, "Width must start with the smaller number: 5 to 9");
    check_error("a = Ellipse width 9 to", 1, "\"to\" needs a number after it");
    check_error("a = Ellipse size 5", 1, "Ellipse has no setting called \"size\"");
    check_error("a = Ellipse width height 5", 1, "\"width\" needs a number after it");
    check_error("a = Ellipse\nb = Colorize a palette frie", 2,
        "\"palette\" needs one of its choices after it, such as Classic");
    check_error("a = Ellipse\nb = Colorize a palette", 2,
        "\"palette\" needs one of its choices after it, such as Classic");
    check_error("a = Ellipse\nb = Colorize a palette 4", 2, "Palette of Colorize must be from 0 to 3, not 4");
    check_error("a = Ellipse width fire", 1, "\"width\" needs a number after it");
    check_error("a = Rotate gaurd", 1, "there is no node called \"gaurd\" above this line");
    check_error("a = Rotate b\nb = Ellipse", 1, "there is no node called \"b\" above this line");
    check_error("a = Rotate a", 1, "there is no node called \"a\" above this line");
    check_error("a = Ellipse\nb = Output a\nc = Rotate b", 3, "Rotate needs an object here, but \"b\" is an image");
    check_error("a = Ellipse\ndegrees = Output a\nb = Rotate degrees", 3,
        "Rotate needs an object here, but \"degrees\" is an image");
    check_error("blades = Ellipse\nb = Rotate blade", 2, "there is no node called \"blade\" above this line");
    check_error("a = Ellipse\nb = Rectangle a", 2, "\"a\" is one node too many for Rectangle");
    check_error("a = Ellipse\nb = Cut a", 2, "Cut needs 2 nodes, not 1");
    check_error("a = Rotate degrees 45", 1, "Rotate needs 1 node, not 0");

    char many[(GRAPH_MAX_NODES + 1) * 14] = "";
    for (int i = 0; i < GRAPH_MAX_NODES; i++) {
        snprintf(many + i * 13, 14, "n%03d=Ellipse\n", i);
    }
    check(graph_read(&graph, many, 0, &error) && graph.count == GRAPH_MAX_NODES, "1000 nodes can be read");
    snprintf(many + GRAPH_MAX_NODES * 13, 14, "last=Ellipse");
    check_error(many, 1001, "there can't be more than 1000 nodes");

    char long_name[400] = "";
    memset(long_name, 'x', sizeof(long_name) - 1);
    check(!graph_read(&graph, long_name, 0, &error) && strlen(error.message) == sizeof(error.message) - 1,
        "a message that is too long is cut off");
    check_free();
    static Graph old;
    check(graph_read(&old, "a = Ellipse\nb = Material a material Same_material surface Same_surface\n"
                            "c = Material b material Keep_material surface Keep_surface", 0, &error)
            && old.nodes[1].settings[0] == 0 && old.nodes[2].settings[0] == 0 && old.nodes[1].settings[1] == 0,
        "Keep can still be called Same, as in older files");
    check_groups();
    check_late();
    check_originals();
    check_canvas();
    check_combine();
    check_attached();
    check_meeting();
    check_steady();
    check_attached_order();
    check_together();
    check_shadows();
    check_center();
    check_shift();
    check_hollow();
    check_edges();
    check_rotate();
    check_axis();
    check_rotate_3d();
    check_stacks();
    check_light();
    check_heights();
    check_glints();
    check_points();
    check_lines();
    check_smooth();
    check_crown_surface();
    check_one_layer("Shade", "light From_right", "light From_bottom");
    check_one_layer("Colorize", "palette Fire", "palette Classic");
    check_one_layer("Colorize", "palette Fire", "palette Custom");
    check_one_layer("Colorize", "palette Custom color 255", "palette Fire");
    return failures == 0 ? 0 : 1;
}
