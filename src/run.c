// SPDX-License-Identifier: GPL-3.0-or-later
#include "run.h"

#include "nodes.h"

#include <stdlib.h>
#include <string.h>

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
static bool convert(const Value *value, ValueType from, ValueType to, double canvas, Value *result)
{
    const Node shade = {.kind = NODE_SHADE, .settings = {canvas}};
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

// The result keeps its size and place, so that everything else stays where it is.
static void hide_value(NodeKind kind, Value *value)
{
    const ValueType type = node_info(kind)->output;
    if (type == VALUE_IMAGE) {
        memset(value->image.pixels, 0, (size_t)value->image.width * value->image.height * sizeof(Color));
    } else if (type == VALUE_SHADED) {
        memset(value->shaded.pixels, 0, (size_t)value->shaded.width * value->shaded.height * sizeof(ShadedPixel));
    }
    for (int i = 0; type <= VALUE_OBJECT && i < value->object.count; i++) {
        value->object.layers[i].hidden = true;
    }
}

// The layers of a combined object are in the order of its inputs.
static void hide_inputs(const Node *node, const Value *const *inputs, Object *object)
{
    int layer = 0;
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        const int end = layer + (inputs[i] != NULL ? inputs[i]->object.count : 0);
        for (; layer < end; layer++) {
            object->layers[layer].hidden = object->layers[layer].hidden || node->hidden_inputs[i];
        }
    }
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
            const double canvas = node_info(NODE_SHADE)->settings[0].start;
            ran = convert(&values[source], type, info->inputs[i], canvas, &converted[i]);
            inputs[i] = &converted[i];
        }
    }
    ran = ran && node_run(node, inputs, &values[index]);
    if (ran && node->kind == NODE_COMBINE) {
        hide_inputs(node, inputs, &values[index].object);
    }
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

// Like graph_run, but also makes an image of an object, with this canvas size.
static bool run_result(const Graph *graph, int index, double canvas, Image *image)
{
    *image = (Image){0};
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
            if (ran && graph->nodes[order[i]].hidden) {
                hide_value(graph->nodes[order[i]].kind, &values[order[i]]);
            }
        }
    }
    const ValueType type = node_info(graph->nodes[index].kind)->output;
    if (ran && type != VALUE_IMAGE) {
        Value converted = {0};
        ran = convert(&values[index], type, VALUE_IMAGE, canvas, &converted);
        *image = converted.image;
    } else if (ran) {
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

bool graph_run(const Graph *graph, int index, Image *image)
{
    *image = (Image){0};
    return index >= 0 && index < graph->count && node_info(graph->nodes[index].kind)->output == VALUE_IMAGE
        && run_result(graph, index, 0, image);
}

// Tells whether this node has a result that can be shown and that no other node uses.
static bool is_loose(const Graph *graph, int index)
{
    int node, input;
    bool loose = node_info(graph->nodes[index].kind)->output != VALUE_PALETTE
        && !graph_find_empty(graph, index, &node, &input);
    for (int i = 0; i < graph->count * NODE_MAX_INPUTS; i++) {
        loose = loose && graph->nodes[i / NODE_MAX_INPUTS].inputs[i % NODE_MAX_INPUTS] != index;
    }
    return loose;
}

// Covers what was there before. Both pictures have the same middle.
static void put_image(Image *image, const Image *top)
{
    const int left = (image->width - top->width) / 2, above = (image->height - top->height) / 2;
    for (int i = 0; i < top->width * top->height; i++) {
        if (top->pixels[i].a > 0) {
            image_set(image, left + i % top->width, above + i / top->width, top->pixels[i]);
        }
    }
}

// Objects have no size of their own, so they get the largest canvas of all Shade nodes.
static double largest_canvas(const Graph *graph)
{
    double canvas = node_info(NODE_SHADE)->settings[0].start;
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[i];
        canvas = node->kind == NODE_SHADE && node->settings[0] > canvas ? node->settings[0] : canvas;
    }
    return canvas;
}

static bool is_shape(const Graph *graph, int index)
{
    const NodeInfo *info = node_info(graph->nodes[index].kind);
    return info->input_count == 0 && info->output != VALUE_PALETTE;
}

// Marks every node that the result shows, so not those that are only behind closed eyes.
static void find_shown(const Graph *graph, int result, const int *order, bool *shown)
{
    shown[result] = true;
    for (int i = graph->count - 1; i >= 0; i--) {
        const Node *node = &graph->nodes[order[i]];
        shown[order[i]] = shown[order[i]] && !node->hidden;
        for (int j = 0; shown[order[i]] && j < NODE_MAX_INPUTS; j++) {
            if (node->inputs[j] != NO_NODE && !node->hidden_inputs[j]) {
                shown[node->inputs[j]] = true;
            }
        }
    }
}

int graph_layers(const Graph *graph, Layer *layers, int max)
{
    int order[GRAPH_MAX_NODES], count = 0, empty, input;
    if (!graph_order(graph, order)) {
        return 0;
    }
    for (int i = 0; i < graph->count; i++) {
        bool needed[GRAPH_MAX_NODES] = {false}, shown[GRAPH_MAX_NODES] = {false};
        if (is_loose(graph, i) && find_needed(graph, i, order, needed, &empty, &input)) {
            find_shown(graph, i, order, shown);
        }
        for (int j = 0; j < graph->count && count < max; j++) {
            if (shown[j] && is_shape(graph, j)) {
                layers[count] = (Layer){j, i};
                count++;
            }
        }
    }
    return count;
}

bool graph_run_layer(const Graph *graph, Layer layer, Image *image)
{
    // Hiding all other shapes leaves this one where it is.
    Graph copy = *graph;
    for (int i = 0; i < copy.count; i++) {
        copy.nodes[i].hidden = copy.nodes[i].hidden || (i != layer.shape && is_shape(graph, i));
    }
    return run_result(&copy, layer.result, largest_canvas(graph), image);
}

bool graph_run_all(const Graph *graph, Image *image)
{
    const double canvas = largest_canvas(graph);
    bool made = image_create(image, (int)canvas, (int)canvas);
    for (int i = 0; made && i < graph->count; i++) {
        if (is_loose(graph, i)) {
            Image one;
            made = run_result(graph, i, canvas, &one);
            if (made) {
                put_image(image, &one);
            }
            image_free(&one);
        }
    }
    if (!made) {
        image_free(image);
    }
    return made;
}
