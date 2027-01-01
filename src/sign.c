// SPDX-License-Identifier: GPL-3.0-or-later
#include "sign.h"

#include "painting.h"

#include <string.h>

// Like hashCode in Java: the same bytes always give the same number, and others almost certainly give another one.
static uint64_t add_bytes(uint64_t sign, const void *bytes, size_t size)
{
    for (size_t i = 0; i < size; i++) {
        sign = (sign ^ ((const unsigned char *)bytes)[i]) * 1099511628211u;
    }
    return sign;
}

static uint64_t add_number(uint64_t sign, double number)
{
    return add_bytes(sign, &number, sizeof(number));
}

// Pixel by pixel, because while the user paints, the number of the painting stays the same.
static uint64_t add_painting(uint64_t sign, int number)
{
    const Painting *painting = painting_get(number);
    sign = add_number(add_number(sign, painting->left), painting->top);
    sign = add_number(add_number(sign, painting->width), painting->height);
    return add_bytes(sign, painting->pixels, (size_t)painting->width * painting->height * sizeof(Color));
}

// One number after the other, because there can be anything in the gaps of a struct.
static uint64_t add_node(uint64_t sign, const Node *node, const uint64_t *signs)
{
    const NodeInfo *info = node_info(node->kind);
    sign = add_number(add_number(sign, node->kind), node->hidden);
    for (int i = 0; i < NODE_MAX_SETTINGS && info->settings[i].name != NULL; i++) {
        sign = info->settings[i].painting ? add_painting(sign, (int)node->settings[i])
                                          : add_number(sign, node->settings[i]);
    }
    for (int i = 0; i < node->point_count; i++) {
        sign = add_number(add_number(sign, node->points[i].place.x), node->points[i].place.y);
        sign = add_number(sign, node->points[i].corner);
    }
    for (int i = 0; i < info->input_count; i++) {
        const Attachment *attached = &node->attached[i];
        const uint64_t input = node->inputs[i] != NO_NODE ? signs[node->inputs[i]] : 0;
        sign = add_number(add_bytes(sign, &input, sizeof(input)), node->hidden_inputs[i]);
        sign = add_number(add_number(sign, attached->side), attached->to);
        sign = add_number(add_number(sign, attached->distance), attached->shift);
    }
    return add_bytes(sign, node->text, strlen(node->text));
}

bool graph_sign(const Graph *graph, uint64_t *signs)
{
    int order[GRAPH_MAX_NODES];
    if (!graph_order(graph, order)) {
        return false;
    }
    uint64_t start = 14695981039346656037u;
    for (int i = 0; i < graph->count; i++) {
        // It decides about the size of every picture.
        for (int j = 0; graph->nodes[i].kind == NODE_OUTPUT && j < NODE_MAX_SETTINGS; j++) {
            start = add_number(start, graph->nodes[i].settings[j]);
        }
    }
    start = add_number(start, graph->only_offered);
    for (int i = 0; i < graph->color_count; i++) {
        start = add_number(start, graph->colors[i]);
    }
    for (int i = 0; i < graph->count; i++) {
        signs[order[i]] = add_node(start, &graph->nodes[order[i]], signs) | 1;
    }
    return true;
}
