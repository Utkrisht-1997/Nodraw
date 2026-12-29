// SPDX-License-Identifier: GPL-3.0-or-later
#include "graph.h"

#include <stdbool.h>
#include <stdio.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

int main(void)
{
    const char *types[] = {"part", "object", "shaded object", "palette", "image"};
    bool all_named = true;
    for (int kind = 0; kind < NODE_KIND_COUNT; kind++) {
        const NodeInfo *info = node_info((NodeKind)kind);
        all_named = all_named && info->name != NULL;
        printf("%-9s gives: %-14s needs:", info->name != NULL ? info->name : "?", types[info->output]);
        for (int i = 0; i < info->input_count; i++) {
            printf("%s %s", i == 0 ? "" : ",", types[info->inputs[i]]);
        }
        printf("%s\n", info->input_count == 0 ? " nothing" : "");
    }
    check(all_named, "every kind of node is described");

    Graph graph = {0};
    const int blade = graph_add(&graph, NODE_BLADE);
    const int color = graph_add(&graph, NODE_COLOR);
    check(blade == 0 && color == 1, "nodes are numbered from 0");
    check(graph.nodes[color].kind == NODE_COLOR, "a node remembers its kind");
    check(graph.nodes[color].inputs[0] == NO_NODE, "a new node has nothing connected");

    while (graph.count < GRAPH_MAX_NODES) {
        graph_add(&graph, NODE_BLADE);
    }
    check(graph_add(&graph, NODE_BLADE) == NO_NODE, "a full graph refuses more nodes");
    return failures == 0 ? 0 : 1;
}
