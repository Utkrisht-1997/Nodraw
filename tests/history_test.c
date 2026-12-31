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
    return failures == 0 ? 0 : 1;
}
