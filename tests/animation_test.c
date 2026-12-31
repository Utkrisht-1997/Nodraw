// SPDX-License-Identifier: GPL-3.0-or-later
#include "animation.h"
#include "curve.h"
#include "read.h"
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

// Reads a Move node with these keys, in an animation of 8 frames. Returns its setting Right in each of them.
static void find_values(const char *keys, const char *ending, double values[8])
{
    static Graph graph;
    char text[400];
    ReadError error;
    snprintf(text, sizeof(text), "r = Rectangle\nm = Move r\n%s\no = Output m frames 8 ending %s\n", keys, ending);
    check(graph_read(&graph, text, 0, &error), "the keys can be read");
    for (int i = 0; i < 8; i++) {
        animation_show(&graph, animation_timing(&graph), i);
        values[i] = graph.nodes[1].settings[0];
    }
}

static bool is(const double values[8], const double wanted[8])
{
    bool same = true;
    for (int i = 0; i < 8; i++) {
        same = same && fabs(values[i] - wanted[i]) < 0.01;
    }
    return same;
}

static void check_values(void)
{
    double values[8];
    find_values("keys m right 1 0 even 5 8 even", "Repeats", values);
    check(is(values, (double[]){0, 2, 4, 6, 8, 6, 4, 2}), "it goes to the second key and back to the first");
    find_values("keys m right 1 0 even 5 8 even", "Stops_at_the_end", values);
    check(is(values, (double[]){0, 2, 4, 6, 8, 8, 8, 8}), "or stays there, if it doesn't repeat");
    find_values("keys m right 1 0 5 8", "Repeats", values);
    check(is(values, (double[]){0, 1.25, 4, 6.75, 8, 6.75, 4, 1.25}), "it starts and stops slowly");
    find_values("keys m right 1 0 4 6 7 12", "Stops_at_the_end", values);
    check(values[2] > values[1] + 1 && fabs(values[4] - 8.44) < 0.1 && values[3] == 6 && values[6] == 12,
        "but doesn't stop at a key on the way");
    find_values("keys m right 3 0 jump 6 8", "Repeats", values);
    check(is(values, (double[]){2.816, 0.832, 0, 0, 0, 8, 7.168, 5.184}), "a jump waits for the next key");
    find_values("keys m right 4 7", "Repeats", values);
    check(is(values, (double[]){7, 7, 7, 7, 7, 7, 7, 7}), "a single key is always the same");
    find_values("keys m right 1 2 20 5", "Repeats", values);
    check(is(values, (double[]){2, 2, 2, 2, 2, 2, 2, 2}), "keys after the last frame don't count");
}

static void check_kinds(void)
{
    static Graph graph;
    ReadError error;
    check(graph_read(&graph, "c = Curve\npoints c 0 0 4 4 8 0\nkeys c point 2 1 4 4 even 3 6 0 even\n"
        "keys c kind 1 0 3 2\nkeys c eye 1 0 3 1\nd = Colorize c\nkeys d color 1 16711680 even 3 255 even\n"
        "o = Output d frames 4\n", 0, &error),
        "points, choices, eyes and colors can have keys");
    animation_show(&graph, animation_timing(&graph), 1);
    const Node *curve = &graph.nodes[0];
    check(curve->points[1].place.x == 5 && curve->points[1].place.y == 2, "a point moves in both directions");
    check(curve->settings[0] == 0 && !curve->hidden, "a choice and an eye have nothing in between");
    check(graph.nodes[1].settings[1] == 128 * 65536 + 128, "red, green and blue change on their own");
    animation_show(&graph, animation_timing(&graph), 2);
    check(curve->settings[0] == 2 && curve->hidden, "and change at their key");
    curve_add(&graph.nodes[0], (Point){1, 1});
    check(curve->keys[curve->key_count - 1].setting == KEY_POINT + 2,
        "keys stay with their point when another is added");
    curve_remove(&graph.nodes[0], 2);
    check(curve->key_count == 4 && curve->keys[3].setting == OWN_EYE, "and go away together with it");
}

static void check_files(void)
{
    static Graph graph;
    ReadError error;
    const char *keys = "keys M Right 1 0 4 9.5 even 6 2 jump\n";
    graph_read(&graph, "r = Rectangle\nm = Move r\nkeys m right 1 0 4 9.5 even 6 2 jump\n"
        "o = Output m frames 8\n", 0, &error);
    char *first = graph_write(&graph, NULL);
    animation_show(&graph, animation_timing(&graph), 3);
    char *later = graph_write(&graph, NULL);
    check(first != NULL && later != NULL && strstr(first, keys) != NULL, "a file has the keys");
    check(first != NULL && later != NULL && strcmp(first, later) == 0, "and is the same at every frame");
    free(first);
    free(later);
    const char *const wrong[] = {"keys r width", "keys r width 1", "keys r width 0 5", "keys r width 65 5",
        "keys r width 1 5000", "keys r color 1 5", "keys r point 1 1 5 5", "keys x width 1 5"};
    bool refused = true;
    for (int i = 0; i < 8; i++) {
        char text[100];
        snprintf(text, sizeof(text), "r = Rectangle\n%s\n", wrong[i]);
        refused = refused && !graph_read(&graph, text, 0, &error) && error.line == 2;
    }
    check(refused, "wrong keys are refused");
}

static void check_record(void)
{
    static Graph graph, before;
    ReadError error;
    graph_read(&graph, "r = Rectangle width 10\nc = Curve\nm = Move r\nkeys m right 1 0 even 5 8\n"
        "o = Output m frames 8\n", 0, &error);
    Node *nodes = graph.nodes;
    before = graph;
    nodes[0].settings[0] = 20;
    check(animation_record(&graph, &before, 3, false) && nodes[0].key_count == 0,
        "without all, nothing new gets a key");
    check(animation_record(&graph, &before, 0, true) && nodes[0].key_count == 0, "at the first frame, it isn't needed");
    check(animation_record(&graph, &before, 3, true) && nodes[0].key_count == 2 && nodes[0].keys[0].value == 10
            && nodes[0].keys[1].frame == 3 && nodes[0].keys[1].value == 20,
        "a change makes a key, and one at the start");
    animation_show(&graph, animation_timing(&graph), 2);
    before = graph;
    nodes[2].settings[0] = 1;
    nodes[1].points[1].place.y = 9;
    check(animation_record(&graph, &before, 2, false) && nodes[2].key_count == 3 && nodes[2].keys[1].way == KEY_EVEN,
        "what has keys always gets one, in the same way as the last");
    check(animation_record(&graph, &before, 2, true) && nodes[1].key_count == 2 && nodes[1].keys[1].second == 9,
        "a point gets keys too");
    before = graph;
    graph_remove(&graph, 1);
    check(animation_record(&graph, &before, 2, true) && nodes[1].key_count == 3, "removing a node makes no keys");
}

static void check_menu(void)
{
    static Graph graph;
    ReadError error;
    graph_read(&graph, "g = Group\n  r = Rectangle\n  keys r width 1 5 3 9 even 5 2\n  keys r height 1 4 5 6\nend\n"
        "m = Move g\nkeys m right 1 0 5 8 even\no = Output m frames 8 ending Stops_at_the_end\n", 0, &error);
    const Timing timing = animation_timing(&graph);
    Node *inner = &graph.nodes[1], *move = &graph.nodes[2];
    check(animation_has_keys(&graph, 0, 2) && !animation_has_keys(&graph, 2, 2)
            && animation_has_keys(&graph, NO_NODE, 2),
        "a box has the keys of everything in it");
    check(animation_get_way(&graph, NO_NODE, 4) == -1 && animation_get_way(&graph, 2, 4) == KEY_EVEN,
        "the way is known, if it is the same for all");
    animation_set_way(&graph, NO_NODE, 4, KEY_JUMP);
    check(animation_get_way(&graph, NO_NODE, 4) == KEY_JUMP && inner->keys[0].way == KEY_SMOOTH, "it can be changed");
    check(animation_copy(&graph, 0, timing, 0, 7) && inner->key_count == 7 && inner->keys[3].value == 5
            && move->key_count == 2, "a frame can be copied for one node");
    animation_remove(&graph, NO_NODE, 7);
    check(inner->key_count == 5 && move->key_count == 2, "keys can be removed at one frame");
    animation_show(&graph, timing, 4);
    animation_remove(&graph, NO_NODE, 4);
    check(inner->key_count == 2 && inner->settings[1] == 4 && move->key_count == 0 && move->settings[0] == 0,
        "the last key of a setting goes too, and leaves its value");
    animation_remove(&graph, NO_NODE, -1);
    check(inner->key_count == 0, "or all of them can go");
}

static void check_room(void)
{
    static Node node;
    for (int i = 0; i < NODE_MAX_KEYS; i++) {
        key_set(&node, (Key){.setting = (short)(i % 2), .frame = (short)(40 - i / 2), .value = 1});
    }
    check(node.keys[0].setting == 0 && node.keys[0].frame == 17 && node.keys[24].setting == 1, "keys are in order");
    check(!key_set(&node, (Key){.setting = 1, .frame = 50})
            && key_set(&node, (Key){.setting = 1, .frame = 40, .value = 5})
            && node.keys[47].value == 5 && node.key_count == NODE_MAX_KEYS, "a full node can still change its keys");
}

int main(void)
{
    check_values();
    check_kinds();
    check_files();
    check_record();
    check_menu();
    check_room();
    return failures == 0 ? 0 : 1;
}
