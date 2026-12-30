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

// Runs the nodes that were left out between two types: Shade, Color or both.
// The caller must free the result with value_free, even after a failure.
static bool convert(const Value *value, ValueType from, ValueType to, Value *result)
{
    const Node shade = {.kind = NODE_SHADE, .settings = {node_info(NODE_SHADE)->settings[0].start}};
    const Node color = {.kind = NODE_COLOR};
    if (to == VALUE_SHADED) {
        return node_run(&shade, (const Value *[NODE_MAX_INPUTS]){value}, result);
    }
    if (from == VALUE_SHADED) {
        return node_run(&color, (const Value *[NODE_MAX_INPUTS]){value}, result);
    }
    Value shaded = {0};
    const bool ran = node_run(&shade, (const Value *[NODE_MAX_INPUTS]){value}, &shaded)
        && node_run(&color, (const Value *[NODE_MAX_INPUTS]){&shaded}, result);
    value_free(NODE_SHADE, &shaded);
    return ran;
}

static bool run_node(const Graph *graph, int index, Value *values)
{
    const Node *node = &graph->nodes[index];
    const NodeInfo *info = node_info(node->kind);
    const Value *inputs[NODE_MAX_INPUTS] = {0};
    Value converted[NODE_MAX_INPUTS] = {0};
    bool ran = true;
    for (int i = 0; ran && i < info->input_count; i++) {
        const int source = node->inputs[i];
        if (source == NO_NODE) {
            continue;
        }
        const ValueType type = node_info(graph->nodes[source].kind)->output;
        inputs[i] = &values[source];
        // A part is an object too, so it needs no conversion.
        if (type != info->inputs[i] && info->inputs[i] > VALUE_OBJECT) {
            ran = convert(&values[source], type, info->inputs[i], &converted[i]);
            inputs[i] = &converted[i];
        }
    }
    ran = ran && node_run(node, inputs, &values[index]);
    for (int i = 0; i < info->input_count; i++) {
        if (inputs[i] == &converted[i]) {
            value_free(info->inputs[i] == VALUE_SHADED ? NODE_SHADE : NODE_COLOR, &converted[i]);
        }
    }
    return ran;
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
            ran = run_node(graph, order[i], values);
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
