// SPDX-License-Identifier: GPL-3.0-or-later
#include "history.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static void check_palette(void)
{
    static Graph picture, others;
    static History history;
    int inside;
    graph_add(&picture, NODE_OUTPUT);
    history_add(&history, &picture, &others, NO_NODE);
    picture.colors[0] = 255;
    picture.color_count = 1;
    picture.only_offered = true;
    history_add(&history, &picture, &others, NO_NODE);
    check(history_go(&history, -1, &picture, &others, &inside) && picture.color_count == 0
            && !picture.only_offered,
        "undo takes back a palette");
    check(history_go(&history, 1, &picture, &others, &inside) && picture.color_count == 1 && picture.colors[0] == 255,
        "and redo brings it again");
    history_clear(&history);
}

// Large drawings get fewer steps, so that they don't fill the memory. The last one is always there.
static void check_large(void)
{
    static History history;
    static Graph graph, originals;
    int inside = NO_NODE;
    while (graph_add(&graph, NODE_ELLIPSE) != NO_NODE) {
    }
    for (int i = 0; i < 120; i++) {
        graph_set(&graph, 0, 0, i % 2 + 5);
        history_add(&history, &graph, &originals, NO_NODE);
    }
    check(history.count == HISTORY_MAX_NODES / GRAPH_MAX_NODES && history.now == history.count - 1,
        "a full graph has as many steps as fit");
    check(history_go(&history, -1, &graph, &originals, &inside) && graph.nodes[0].settings[0] == 5,
        "the last step can still be undone");
    history_clear(&history);
}

int main(void)
{
    static History history;
    static Graph graph, originals;
    int inside = NO_NODE;
    history_add(&history, &graph, &originals, NO_NODE);
    check(!history_can_go(&history, -1) && !history_can_go(&history, 1), "at first, there is nothing to undo");

    const int ball = graph_add(&graph, NODE_ELLIPSE);
    history_add(&history, &graph, &originals, NO_NODE);
    graph_set(&graph, ball, 0, 5);
    graph_add(&originals, NODE_GROUP);
    history_add(&history, &graph, &originals, NO_NODE);
    history_add(&history, &graph, &originals, 7);
    check(history.count == 3, "without a change, there is no new step");

    check(history_go(&history, -1, &graph, &originals, &inside) && graph.nodes[ball].settings[0] == 16
            && originals.count == 0 && inside == NO_NODE,
        "undo brings back a setting and the originals");
    check(history_go(&history, -1, &graph, &originals, &inside) && graph.count == 0, "undo takes a new node away");
    check(!history_go(&history, -1, &graph, &originals, &inside), "before the first step there is nothing");
    check(history_go(&history, 1, &graph, &originals, &inside) && history_go(&history, 1, &graph, &originals, &inside)
            && graph.nodes[ball].settings[0] == 5 && originals.count == 1 && inside == 7,
        "both can be done again, with the group that was open");
    check(!history_go(&history, 1, &graph, &originals, &inside), "after the last step there is nothing");

    history_go(&history, -1, &graph, &originals, &inside);
    graph_set(&graph, ball, 0, 30);
    history_add(&history, &graph, &originals, NO_NODE);
    check(!history_can_go(&history, 1) && history.count == 3, "a new change replaces what was undone");

    for (int i = 0; i < 2 * HISTORY_MAX; i++) {
        graph_set(&graph, ball, 1, 1 + i % 60);
        history_add(&history, &graph, &originals, NO_NODE);
    }
    int steps = 0;
    while (history_go(&history, -1, &graph, &originals, &inside)) {
        steps++;
    }
    check(steps == HISTORY_MAX - 1 && graph.nodes[ball].settings[1] == 1 + (HISTORY_MAX) % 60,
        "a full history loses its oldest steps");
    history_clear(&history);
    check(!history_can_go(&history, 1), "after clearing, it is empty");
    check_palette();
    check_large();
    return failures == 0 ? 0 : 1;
}
