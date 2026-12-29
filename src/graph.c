// SPDX-License-Identifier: GPL-3.0-or-later
#include "graph.h"

static const NodeInfo infos[NODE_KIND_COUNT] = {
    [NODE_BLADE] = {"Blade", VALUE_PART, 0, {0}},
    [NODE_GUARD] = {"Guard", VALUE_PART, 0, {0}},
    [NODE_HANDLE] = {"Handle", VALUE_PART, 0, {0}},
    [NODE_POMMEL] = {"Pommel", VALUE_PART, 0, {0}},
    [NODE_ASSEMBLE] = {"Assemble", VALUE_OBJECT, 4, {VALUE_PART, VALUE_PART, VALUE_PART, VALUE_PART}},
    [NODE_ROTATE] = {"Rotate", VALUE_OBJECT, 1, {VALUE_OBJECT}},
    [NODE_SHADE] = {"Shade", VALUE_SHADED, 1, {VALUE_OBJECT}},
    [NODE_PALETTE] = {"Palette", VALUE_PALETTE, 0, {0}},
    [NODE_COLOR] = {"Color", VALUE_IMAGE, 2, {VALUE_SHADED, VALUE_PALETTE}},
    [NODE_OUTLINE] = {"Outline", VALUE_IMAGE, 1, {VALUE_IMAGE}},
};

const NodeInfo *node_info(NodeKind kind)
{
    return &infos[kind];
}

int graph_add(Graph *graph, NodeKind kind)
{
    if (graph->count >= GRAPH_MAX_NODES) {
        return NO_NODE;
    }
    graph->nodes[graph->count] = (Node){kind, {NO_NODE, NO_NODE, NO_NODE, NO_NODE}};
    return graph->count++;
}

static bool has_node(const Graph *graph, int index)
{
    return index >= 0 && index < graph->count;
}

bool graph_connect(Graph *graph, int from, int to, int input)
{
    if (!has_node(graph, from) || !has_node(graph, to)) {
        return false;
    }
    const NodeInfo *source = node_info(graph->nodes[from].kind);
    const NodeInfo *target = node_info(graph->nodes[to].kind);
    if (input < 0 || input >= target->input_count || source->output != target->inputs[input]) {
        return false;
    }

    int *connection = &graph->nodes[to].inputs[input];
    const int previous = *connection;
    *connection = from;

    int order[GRAPH_MAX_NODES];
    if (!graph_order(graph, order)) {
        *connection = previous;
        return false;
    }
    return true;
}

static bool is_ready(const Node *node, const bool placed[GRAPH_MAX_NODES])
{
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        if (node->inputs[i] != NO_NODE && !placed[node->inputs[i]]) {
            return false;
        }
    }
    return true;
}

bool graph_order(const Graph *graph, int order[GRAPH_MAX_NODES])
{
    bool placed[GRAPH_MAX_NODES] = {false};
    int count = 0;
    while (count < graph->count) {
        const int count_before = count;
        for (int i = 0; i < graph->count; i++) {
            if (!placed[i] && is_ready(&graph->nodes[i], placed)) {
                placed[i] = true;
                order[count++] = i;
            }
        }
        // Every node left is waiting for another one, so there is a loop.
        if (count == count_before) {
            return false;
        }
    }
    return true;
}
