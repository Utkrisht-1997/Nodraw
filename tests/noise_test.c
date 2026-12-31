// SPDX-License-Identifier: GPL-3.0-or-later
#include "noise.h"
#include "read.h"
#include "run.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

// A square of wood that goes through these nodes. The caller must free the image with image_free.
static Image draw(const char *nodes, Drawing drawing)
{
    static Graph graph;
    char text[512];
    ReadError error;
    Image image = {0};
    snprintf(text, sizeof(text), "s = Rectangle width 20 height 20\na = Material s material Wood surface Flat\n"
        "%so = Output z\n", nodes);
    if (!graph_read(&graph, text, 0, &error) || !graph_run_as(&graph, graph_output(&graph), drawing, &image)) {
        check(false, "the graph runs");
    }
    return image;
}

// How many pixels differ, if the second picture is this much further to the right.
static int count_different(const char *first, const char *second, Drawing drawing, int right)
{
    Image a = draw(first, drawing), b = draw(second, drawing);
    int count = 0;
    for (int i = 0; i < a.width * a.height; i++) {
        const Color one = image_get(&a, i % a.width, i / a.width);
        const Color other = image_get(&b, i % a.width + right, i / a.width);
        count += memcmp(&one, &other, sizeof(Color)) != 0;
    }
    image_free(&a);
    image_free(&b);
    return count;
}

int main(void)
{
    const Noise noise = {1, 4, 4, 7}, other = {1, 4, 4, 8};
    bool near = true, inside = true;
    double low = 1, high = 0, change = 0;
    for (int i = 0; i < 400; i++) {
        const Point point = {i % 20 * 1.7 - 9, i / 20 * 1.3 - 9};
        const double value = noise_at(&noise, point);
        near = near && fabs(noise_at(&noise, point_move(point, 0.01, 0)) - value) < 0.02;
        inside = inside && value >= 0 && value <= 1;
        low = fmin(low, value);
        high = fmax(high, value);
        change = fmax(change, fabs(noise_at(&other, point) - value));
    }
    check(near && inside && low < 0.1 && high > 0.9 && change > 0.5, "noise is smooth, and different for each seed");

    const char *plain = "z = Layer a\n", *patches = "z = Noise a amount 50 width 3 height 3\n";
    const int changed = count_different(plain, patches, DRAW_FINISHED, 0);
    check(changed > 100 && changed < 300, "about half of the pixels change their shade");
    check(count_different(plain, patches, DRAW_COLORS, 0) == changed, "a game with its own light has the same patches");
    check(count_different(plain, "z = Noise a amount 0\n", DRAW_FINISHED, 0) == 0, "no amount changes nothing");
    check(count_different(patches, "b = Noise a amount 50 width 3 height 3\nz = Move b right 3\n",
              DRAW_FINISHED, 3) == 0,
        "the patches move with the object");
    check(count_different("b = Noise a amount 50 width 6 height 3\nz = Rotate b degrees 90\n",
              "b = Noise a amount 50 width 6 height 3\nc = Rotate b degrees 45\nz = Rotate c degrees 45\n",
              DRAW_COLORS, 0) == 0, "the patches turn with the object");

    const char *bumps = "z = Noise a changes Bumps amount 80\n";
    check(count_different(plain, bumps, DRAW_FINISHED, 0) > 50 && count_different(plain, bumps, DRAW_NORMALS, 0) > 300,
        "bumps catch the light");
    check(count_different(plain, bumps, DRAW_COLORS, 0) == 0, "bumps have no color of their own");
    check(count_different(bumps, "b = Noise a changes Bumps amount 80\n"
              "z = Material b material Keep_material surface Flat\n", DRAW_FINISHED, 0) == 0,
        "another surface keeps the bumps");

    const char *spots = "z = Noise a changes Color amount 30 color 16711680\n";
    const int red = count_different(plain, spots, DRAW_COLORS, 0);
    check(red > 60 && red < 180 && count_different(plain, spots, DRAW_NORMALS, 0) == 0,
        "spots only have another color");
    const char *rough = "z = Noise a changes Edges amount 100\n";
    const int gone = count_different(plain, rough, DRAW_FINISHED, 0);
    check(gone > 20 && gone < 200 && count_different(plain, rough, DRAW_HEIGHTS, 0) == gone, "rough edges miss pixels");
    check(count_different(plain, "b = Edges a top Top_flat right Right_flat left Left_flat\n"
              "z = Noise b changes Edges amount 100\n", DRAW_FINISHED, 0) == 0, "a flat edge stays straight");
    return failures;
}
