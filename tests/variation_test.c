// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"
#include "variation.h"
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

static Graph graph, other;

static bool read(Graph *into, const char *text, uint32_t seed)
{
    ReadError error;
    return graph_read(into, text, seed, &error);
}

static void check_apply(void)
{
    // Black to a dark red, so there must never be any green or blue.
    const char *text = "r = Rectangle width 10 height 10\nvary r width 5 8\nc = Colorize r color 0\n"
                       "vary c color 0 6553600\no = Output c\n";
    check(read(&graph, text, 0) && variation_exists(&graph), "a file can have ranges");
    check(graph.nodes[0].settings[0] == 10, "opening it changes nothing");
    bool in_range = true, color = true;
    int found[4] = {0};
    for (uint32_t seed = 1; seed <= 100; seed++) {
        variation_apply(&graph, seed);
        const double width = graph.nodes[0].settings[0], red = graph.nodes[1].settings[1];
        in_range = in_range && width >= 5 && width <= 8 && width == floor(width) && graph.nodes[0].settings[1] == 10;
        color = color && fmod(red, 65536) == 0 && red <= 6553600;
        found[in_range ? (int)width - 5 : 0]++;
    }
    check(in_range && found[0] > 0 && found[1] > 0 && found[2] > 0 && found[3] > 0, "every value in a range comes up");
    check(color, "a color is between its two others");
    other = graph;
    variation_apply(&graph, 7);
    variation_apply(&other, 7);
    check(memcmp(&graph, &other, sizeof(Graph)) == 0, "the same seed gives the same variation");
    char *written = graph_write(&graph, NULL);
    check(written != NULL && read(&other, written, 0) && other.nodes[0].ranges[0].on && other.nodes[0].ranges[0].to == 8
            && other.nodes[1].ranges[1].to == 6553600, "saving keeps the ranges");
    free(written);
}

static void check_old_files(void)
{
    // A file with "to" gives the same with the seed, and with the ranges that it gets.
    const char *text = "long_name = Rectangle width 5 to 60 height 3 to 40\no = Output long_name\n";
    bool same = read(&graph, text, 0);
    for (uint32_t seed = 1; seed <= 20; seed++) {
        same = same && read(&other, text, seed);
        variation_apply(&graph, seed);
        same = same && graph.nodes[0].settings[0] == other.nodes[0].settings[0]
            && graph.nodes[0].settings[1] == other.nodes[0].settings[1];
    }
    check(same, "older files keep their pictures");
    check(!read(&graph, "r = Rectangle\nvary r width 9 5\no = Output r\n", 0),
        "a range starts with the smaller number");
    check(!read(&graph, "r = Rectangle\nvary r width 9 5000\no = Output r\n", 0), "it stays inside of the limits");
    check(!read(&graph, "r = Rectangle\no = Output r\nvary o width 9 50\n", 0), "the canvas always stays");
}

static void check_suggest(void)
{
    read(&graph, "r = Rectangle width 40 height 1\np = Polygon star 0.1\nm = Material r\no = Output r\n", 0);
    const Range width = variation_suggest(&graph.nodes[0], 0), height = variation_suggest(&graph.nodes[0], 1);
    check(width.from == 30 && width.to == 50 && height.from == 1 && height.to == 3, "a range fits to the value");
    const Range star = variation_suggest(&graph.nodes[1], 3), material = variation_suggest(&graph.nodes[2], 0);
    check(star.from == 0 && fabs(star.to - 0.3) < 0.001 && material.from == 0 && material.to == 8,
        "decimals and choices work too");
}

static void check_keys(void)
{
    read(&graph, "r = Rectangle width 10\nvary r width 20 30\nkeys r width 1 10 5 12\no = Output r frames 8\n", 0);
    variation_apply(&graph, 3);
    check(graph.nodes[0].settings[0] == 10, "what moves isn't changed");
}

int main(void)
{
    check_apply();
    check_old_files();
    check_suggest();
    check_keys();
    return failures == 0 ? 0 : 1;
}
