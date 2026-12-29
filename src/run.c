// SPDX-License-Identifier: GPL-3.0-or-later
#include "run.h"

#include "nodes.h"

#include <stdlib.h>

// Parts can be left out, and Color has a palette of its own.
static bool is_optional(ValueType type)
{
    return type == VALUE_PART || type == VALUE_PALETTE;
}

// Marks the node and everything it depends on. If a needed input is empty, it returns
// false and gives the node and the number of that input.
static bool find_needed(const Graph *graph, int index, const int *order, bool *needed, int *empty, int *input)
{
    needed[index] = true;
    // Going backwards, a node is always reached after the nodes that use it.
    for (int i = graph->count - 1; i >= 0; i--) {
        const Node *node = &graph->nodes[order[i]];
        for (int j = 0; needed[order[i]] && j < node_info(node->kind)->input_count; j++) {
            if (node->inputs[j] != NO_NODE) {
                needed[node->inputs[j]] = true;
            } else if (!is_optional(node_info(node->kind)->inputs[j])) {
                *empty = order[i];
                *input = j;
                return false;
            }
        }
    }
    return true;
}

static bool run_node(const Node *node, Value *values, Value *output)
{
    const Value *inputs[NODE_MAX_INPUTS] = {0};
    for (int i = 0; i < node_info(node->kind)->input_count; i++) {
        inputs[i] = node->inputs[i] != NO_NODE ? &values[node->inputs[i]] : NULL;
    }
    return node_run(node, inputs, output);
}

bool graph_find_empty(const Graph *graph, int index, int *node, int *input)
{
    int order[GRAPH_MAX_NODES];
    bool needed[GRAPH_MAX_NODES] = {false};
    return index >= 0 && index < graph->count && graph_order(graph, order)
        && !find_needed(graph, index, order, needed, node, input);
}

bool graph_run(const Graph *graph, int index, Image *image)
{
    *image = (Image){0};
    if (index < 0 || index >= graph->count || node_info(graph->nodes[index].kind)->output != VALUE_IMAGE) {
        return false;
    }
    int order[GRAPH_MAX_NODES], empty, input;
    bool needed[GRAPH_MAX_NODES] = {false};
    if (!graph_order(graph, order) || !find_needed(graph, index, order, needed, &empty, &input)) {
        return false;
    }

    // Too big for the stack. Starting at zero makes every value safe to free.
    Value *values = calloc((size_t)graph->count, sizeof(Value));
    if (values == NULL) {
        return false;
    }
    bool ran = true;
    for (int i = 0; ran && i < graph->count; i++) {
        if (needed[order[i]]) {
            ran = run_node(&graph->nodes[order[i]], values, &values[order[i]]);
        }
    }
    if (ran) {
        // The caller owns this image now, so it must not be freed below.
        *image = values[index].image;
        values[index].image = (Image){0};
    }
    for (int i = 0; i < graph->count; i++) {
        value_free(graph->nodes[i].kind, &values[i]);
    }
    free(values);
    return ran;
}
