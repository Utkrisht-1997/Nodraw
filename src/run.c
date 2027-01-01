// SPDX-License-Identifier: GPL-3.0-or-later
#include "run.h"

#include "colors.h"
#include "nodes.h"
#include "tileset.h"

#include <stdlib.h>
#include <string.h>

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
            } else if (node_info(node->kind)->inputs[j] != VALUE_PART
                && node_info(node->kind)->inputs[j] != VALUE_AXIS) {
                *empty = order[i];
                *input = j;
                return false;
            }
        }
    }
    return true;
}

// Every picture of a graph has the size that its Output node asks for.
static Canvas find_canvas(const Graph *graph)
{
    const SettingInfo *infos = node_info(NODE_OUTPUT)->settings;
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].kind == NODE_OUTPUT) {
            const double *settings = graph->nodes[i].settings;
            return (Canvas){(int)settings[0], (int)settings[1], settings[2] == 1 || settings[2] == 2,
                settings[2] == 1 || settings[2] == 3, settings[6] == 1};
        }
    }
    return (Canvas){(int)infos[0].start, (int)infos[1].start, false, false, false};
}

// The result keeps its size and place, so that everything else stays where it is.
static void hide_value(NodeKind kind, Value *value)
{
    const ValueType type = node_info(kind)->output;
    if (type == VALUE_IMAGE) {
        memset(value->image.pixels, 0, (size_t)value->image.width * value->image.height * sizeof(Color));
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

static bool is_shape(const Graph *graph, int index)
{
    return graph->nodes[index].kind != NODE_AXIS && node_info(graph->nodes[index].kind)->input_count == 0;
}

// How to draw a result.
typedef struct {
    int layer;  // Shows only this one, or all of them for NO_NODE.
    bool alone; // Then it also takes away a line that goes around other layers as well.
    Drawing drawing;
} Look;

static void hide_other_layers(Object *object, Look look)
{
    for (int i = 0; look.alone && i < object->count; i++) {
        Part *line = &object->layers[i];
        int owner = NO_NODE;
        bool shared = false;
        for (int j = i - line->around; j < i && line->cutters == 0; j++) {
            const Part *part = &object->layers[j];
            if (part->shape.count > 0 && !part->cutter) {
                shared = shared || (owner != NO_NODE && part->layer != owner);
                owner = part->layer;
            }
        }
        line->around = shared ? 0 : line->around;
    }
    for (int i = 0; i < object->count; i++) {
        // A hidden cutter would not cut, and then the layer would have no hole.
        const bool other = object->layers[i].layer != look.layer && !object->layers[i].cutter;
        object->layers[i].hidden = object->layers[i].hidden || other;
    }
}

// The marks of one node that were found so far.
typedef struct {
    int node;
    Line *marks;
    int count, max;
} Search;

static void find_marks(const Graph *graph, const Object *object, Search *search)
{
    if (search != NULL) {
        search->count = object_marks(object, find_canvas(graph), search->marks, search->count, search->max);
    }
}

// The second point shows the direction. It is near, because Taper bends what is far away.
static Line axis_mark(const Node *axis)
{
    const Point point = {axis->settings[0], axis->settings[1]};
    return (Line){point, point_rotate(point_move(point, 0, -1), point, axis->settings[2]), point};
}

static Line find_mark(const Graph *graph, int index, int axis)
{
    const Node *node = &graph->nodes[index];
    if (axis != NO_NODE) {
        return axis_mark(&graph->nodes[axis]);
    }
    if (node->kind == NODE_CURVE || node->kind == NODE_PAINT) {
        return (Line){{0, 0}, {1, 0}, {0, 1}};
    }
    const int first = node->kind == NODE_BEND ? 2 : 1;
    const Point point = {node->settings[first], node->settings[first + 1]};
    return node->kind == NODE_ROTATE_3D ? axis_mark(&(Node){.settings = {0}}) : (Line){point, point, point};
}

// Gives the object the mark of the node that is searched, if this node is it or uses it.
static void add_marks(const Graph *graph, int index, int searched, Object *object)
{
    const Node *node = &graph->nodes[index];
    const bool turns = node->kind == NODE_ROTATE || node->kind == NODE_BEND;
    const bool has_mark = turns || node->kind == NODE_ROTATE_3D || node->kind == NODE_CURVE
        || node->kind == NODE_PAINT;
    const int axis = node_info(node->kind)->inputs[1] == VALUE_AXIS ? node->inputs[1] : NO_NODE;
    if (index == searched ? !has_mark && axis == NO_NODE : axis == NO_NODE || axis != searched) {
        return;
    }
    Line mark = find_mark(graph, index, axis);
    // Rotate and Bend only use the point of their axis.
    mark.to = index == searched && turns ? mark.from : mark.to;
    for (int i = 0; i < object->count; i++) {
        object->layers[i].shape.guides[MARK_FROM] = mark.from;
        object->layers[i].shape.guides[MARK_TO] = mark.to;
        object->layers[i].shape.guides[MARK_DOWN] = mark.down;
        object->layers[i].shape.marked = true;
    }
}

// Search can be NULL.
static bool run_node(const Graph *graph, int index, Look look, Value *values, Search *search)
{
    const Node *node = &graph->nodes[index];
    const NodeInfo *info = node_info(node->kind);
    const Value *inputs[NODE_MAX_INPUTS] = {0};
    Value drawn[NODE_MAX_INPUTS] = {0};
    bool ran = true;
    for (int i = 0; ran && i < info->input_count; i++) {
        const int source = node->inputs[i];
        if (source == NO_NODE) {
            continue;
        }
        const ValueType type = node_info(graph->nodes[source].kind)->output;
        // Until an object is drawn, a Layer node can still change its layers.
        if (look.layer != NO_NODE && type <= VALUE_OBJECT && info->output > VALUE_OBJECT) {
            hide_other_layers(&values[source].object, look);
        }
        inputs[i] = &values[source];
        if (type != VALUE_IMAGE && info->inputs[i] == VALUE_IMAGE) {
            ran = object_draw(&values[source].object, find_canvas(graph), look.drawing, &drawn[i].image);
            inputs[i] = &drawn[i];
            find_marks(graph, &values[source].object, search);
        }
    }
    if (ran && node->kind == NODE_TILESET) {
        // The only node that makes an image from objects.
        const Object *borders[4];
        for (int i = 0; i < 4; i++) {
            borders[i] = inputs[i + 1] != NULL ? &inputs[i + 1]->object : NULL;
        }
        ran = tileset_draw(&inputs[0]->object, borders, (int)node->settings[0], find_canvas(graph), look.drawing,
            &values[index].image);
    } else {
        ran = ran && node_run(node, inputs, &values[index]);
    }
    if (ran && node->kind == NODE_COMBINE) {
        hide_inputs(node, inputs, &values[index].object);
    }
    if (ran && search != NULL) {
        add_marks(graph, index, search->node, &values[index].object);
    }
    const bool starts_layer = node->kind == NODE_LAYER || is_shape(graph, index);
    for (int i = 0; ran && starts_layer && i < values[index].object.count; i++) {
        values[index].object.layers[i].layer = index;
    }
    for (int i = 0; i < info->input_count; i++) {
        image_free(&drawn[i].image);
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

// Like graph_run, but also makes an image of an object. Search can be NULL.
static bool run_result(const Graph *graph, int index, Look look, Image *image, Search *search)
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
            ran = run_node(graph, order[i], look, values, search);
            if (ran && graph->nodes[order[i]].hidden) {
                hide_value(graph->nodes[order[i]].kind, &values[order[i]]);
            }
        }
    }
    const ValueType type = node_info(graph->nodes[index].kind)->output;
    if (ran && type != VALUE_IMAGE) {
        Image drawn;
        if (look.layer != NO_NODE && type <= VALUE_OBJECT) {
            hide_other_layers(&values[index].object, look);
        }
        ran = object_draw(&values[index].object, find_canvas(graph), look.drawing, &drawn);
        *image = drawn;
        find_marks(graph, &values[index].object, search);
    } else if (ran) {
        // The caller owns this image now, so it must not be freed below.
        *image = values[index].image;
        values[index].image = (Image){0};
    }
    // Not the pictures for game light, where a color means something else.
    if (ran && (look.drawing == DRAW_FINISHED || look.drawing == DRAW_COLORS 
            || (look.drawing >= DRAW_SHADES && look.drawing < DRAW_STEP_COUNTS))) {
        colors_limit(graph, image);
    }
    for (int i = 0; i < graph->count; i++) {
        value_free(graph->nodes[i].kind, &values[i]);
    }
    free(values);
    return ran;
}

bool graph_run(const Graph *graph, int index, Image *image)
{
    return graph_run_as(graph, index, DRAW_FINISHED, image);
}

bool graph_run_as(const Graph *graph, int index, Drawing drawing, Image *image)
{
    *image = (Image){0};
    return index >= 0 && index < graph->count && node_info(graph->nodes[index].kind)->output == VALUE_IMAGE
        && run_result(graph, index, (Look){NO_NODE, false, drawing}, image, NULL);
}

static void find_used(const Graph *graph, bool *used)
{
    for (int i = 0; i < graph->count * NODE_MAX_INPUTS; i++) {
        const int input = graph->nodes[i / NODE_MAX_INPUTS].inputs[i % NODE_MAX_INPUTS];
        if (input != NO_NODE) {
            used[input] = true;
        }
    }
}

// Tells whether this node has a result that can be shown and that no other node uses.
static bool is_loose(const Graph *graph, int index, const bool *used)
{
    int node, input;
    const NodeKind kind = graph->nodes[index].kind;
    // The last one takes the longest.
    return !used[index] && kind != NODE_GROUP && kind != NODE_AXIS && !graph_find_empty(graph, index, &node, &input);
}

// Covers what was there before. A tileset is larger than the others, so it is cut off.
static void put_image(Image *image, const Image *top)
{
    for (int i = 0; i < top->width * top->height; i++) {
        if (top->pixels[i].a > 0) {
            image_set(image, i % top->width, i / top->width, top->pixels[i]);
        }
    }
}

// Tells whether something from this input can be seen in the result of the node.
static bool is_shown(const Node *node, int input)
{
    const bool cutter = node->kind == NODE_CUT && input == 1;
    return node->inputs[input] != NO_NODE && !node->hidden_inputs[input] && !cutter;
}

// Marks the layers that the result shows, so not those that are only behind closed eyes.
static void find_layers(const Graph *graph, int result, const int *order, bool *layers)
{
    // Without a visible shape, a Layer node has nothing to show.
    bool visible[GRAPH_MAX_NODES] = {false}, reached[GRAPH_MAX_NODES] = {false};
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[order[i]];
        bool has_shape = is_shape(graph, order[i]);
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            has_shape = has_shape || (is_shown(node, j) && visible[node->inputs[j]]);
        }
        visible[order[i]] = has_shape && !node->hidden;
    }
    reached[result] = true;
    for (int i = graph->count - 1; i >= 0; i--) {
        const int index = order[i];
        const Node *node = &graph->nodes[index];
        const bool shown = reached[index] && visible[index];
        layers[index] = shown && (node->kind == NODE_LAYER || is_shape(graph, index));
        // What is inside a layer is not a layer of its own.
        for (int j = 0; shown && !layers[index] && j < NODE_MAX_INPUTS; j++) {
            if (is_shown(node, j)) {
                reached[node->inputs[j]] = true;
            }
        }
    }
}

int graph_layers(const Graph *graph, Layer *layers, int max)
{
    int order[GRAPH_MAX_NODES], count = 0, empty, input;
    bool used[GRAPH_MAX_NODES] = {false};
    if (!graph_order(graph, order)) {
        return 0;
    }
    find_used(graph, used);
    for (int i = 0; i < graph->count; i++) {
        bool needed[GRAPH_MAX_NODES] = {false}, found[GRAPH_MAX_NODES] = {false};
        if (is_loose(graph, i, used) && find_needed(graph, i, order, needed, &empty, &input)) {
            find_layers(graph, i, order, found);
        }
        for (int j = 0; j < graph->count && count < max; j++) {
            if (found[j]) {
                layers[count] = (Layer){j, i};
                count++;
            }
        }
    }
    return count;
}

// Goes through the inputs in the order in which Combine puts them on top of each other.
static int add_layers(const Graph *graph, int index, int result, const bool *found, bool *seen, Layer *layers,
    int count, int max)
{
    // An object that is used twice is still one layer.
    if (seen[index]) {
        return count;
    }
    seen[index] = true;
    if (found[index] && count < max) {
        layers[count++] = (Layer){index, result};
    }
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        const int input = graph->nodes[index].inputs[i];
        count = input != NO_NODE ? add_layers(graph, input, result, found, seen, layers, count, max) : count;
    }
    return count;
}

int graph_stack(const Graph *graph, int result, Layer *layers, int max)
{
    int order[GRAPH_MAX_NODES], node, input;
    bool found[GRAPH_MAX_NODES] = {false}, seen[GRAPH_MAX_NODES] = {false};
    if (!graph_order(graph, order) || graph_find_empty(graph, result, &node, &input)) {
        return 0;
    }
    find_layers(graph, result, order, found);
    return add_layers(graph, result, result, found, seen, layers, 0, max);
}

bool graph_run_stack(const Graph *graph, int result, const Layer *layers, int count, Image *images)
{
    memset(images, 0, ((size_t)count + 1) * sizeof(Image));
    Image *rest = &images[count];
    bool made = graph_run(graph, result, rest);
    for (int i = 0; made && i < count; i++) {
        made = run_result(graph, result, (Look){layers[i].node, true, DRAW_FINISHED}, &images[i], NULL);
    }
    for (int i = 0; made && i < rest->width * rest->height; i++) {
        Color top = {0};
        for (int j = 0; j < count; j++) {
            // A loose pixel that was cleaned away can still be in its layer.
            images[j].pixels[i] = rest->pixels[i].a > 0 ? images[j].pixels[i] : (Color){0};
            top = images[j].pixels[i].a > 0 ? images[j].pixels[i] : top;
        }
        rest->pixels[i] = memcmp(&top, &rest->pixels[i], sizeof(Color)) == 0 ? (Color){0} : rest->pixels[i];
    }
    return made;
}

bool graph_run_layer(const Graph *graph, Layer layer, Image *image)
{
    return run_result(graph, layer.result, (Look){layer.node, false, DRAW_FINISHED}, image, NULL);
}

bool graph_run_all(const Graph *graph, Image *image)
{
    const Canvas canvas = find_canvas(graph);
    bool made = image_create(image, canvas.width, canvas.height), used[GRAPH_MAX_NODES] = {false};
    find_used(graph, used);
    for (int i = 0; made && i < graph->count; i++) {
        if (is_loose(graph, i, used)) {
            Image one;
            made = run_result(graph, i, (Look){NO_NODE, false, DRAW_FINISHED}, &one, NULL);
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

bool graph_run_node(const Graph *graph, int index, Image *image)
{
    int node, input;
    const int result = graph_result(graph, index);
    if (result == NO_NODE || node_info(graph->nodes[result].kind)->output == VALUE_AXIS
        || graph_find_empty(graph, result, &node, &input)) {
        const Canvas canvas = find_canvas(graph);
        return image_create(image, canvas.width, canvas.height);
    }
    return run_result(graph, result, (Look){NO_NODE, false, DRAW_FINISHED}, image, NULL);
}

static bool draw_value(const Graph *graph, ValueType type, const Value *value, Image *image)
{
    if (type == VALUE_AXIS) {
        return true;
    }
    const bool ready = type == VALUE_IMAGE;
    if (ready ? !image_create(image, value->image.width, value->image.height)
              : !object_draw(&value->object, find_canvas(graph), DRAW_FINISHED, image)) {
        return false;
    }
    if (ready) {
        memcpy(image->pixels, value->image.pixels, (size_t)image->width * image->height * sizeof(Color));
    }
    colors_limit(graph, image);
    return true;
}

bool graph_run_every(const Graph *graph, const bool *wanted, Image *images)
{
    int order[GRAPH_MAX_NODES];
    bool runs[GRAPH_MAX_NODES] = {false}, needed[GRAPH_MAX_NODES] = {false};
    memset(images, 0, (size_t)graph->count * sizeof(Image));
    // Too big for the stack. Starting at zero makes every value safe to free.
    Value *values = calloc((size_t)graph->count + 1, sizeof(Value));
    bool ran = values != NULL && graph_order(graph, order);
    // Backwards, so that a node is reached after the nodes that use it.
    for (int i = graph->count - 1; ran && i >= 0; i--) {
        needed[order[i]] = needed[order[i]] || wanted == NULL || wanted[order[i]];
        for (int j = 0; needed[order[i]] && j < NODE_MAX_INPUTS; j++) {
            if (graph->nodes[order[i]].inputs[j] != NO_NODE) {
                needed[graph->nodes[order[i]].inputs[j]] = true;
            }
        }
    }
    for (int i = 0; ran && i < graph->count; i++) {
        const int index = order[i];
        const Node *node = &graph->nodes[index];
        const NodeInfo *info = node_info(node->kind);
        runs[index] = node->kind != NODE_GROUP && needed[index];
        for (int j = 0; j < info->input_count; j++) {
            const bool must = info->inputs[j] != VALUE_PART && info->inputs[j] != VALUE_AXIS;
            runs[index] = runs[index] && (node->inputs[j] == NO_NODE ? !must : runs[node->inputs[j]]);
        }
        if (!runs[index]) {
            continue;
        }
        ran = run_node(graph, index, (Look){NO_NODE, false, DRAW_FINISHED}, values, NULL);
        if (ran && node->hidden) {
            hide_value(node->kind, &values[index]);
        }
        if (wanted == NULL || wanted[index]) {
            ran = ran && draw_value(graph, info->output, &values[index], &images[index]);
        }
    }
    for (int i = 0; values != NULL && i < graph->count; i++) {
        value_free(graph->nodes[i].kind, &values[i]);
    }
    free(values);
    return ran;
}

int graph_find_marks(const Graph *graph, int index, int result, Line *marks, int max)
{
    Search search = {index, marks, 0, max};
    const NodeKind kind = graph->nodes[index].kind;
    int node, input;
    bool used[GRAPH_MAX_NODES] = {false};
    find_used(graph, used);
    for (int i = 0; i < graph->count; i++) {
        const bool shown = i == result && !graph_find_empty(graph, i, &node, &input);
        Image unused = {0};
        if (shown || (result == NO_NODE && is_loose(graph, i, used))) {
            run_result(graph, i, (Look){NO_NODE, false, DRAW_FINISHED}, &unused, &search);
        }
        image_free(&unused);
    }
    if (search.count == 0 && max > 0 && (kind == NODE_AXIS || kind == NODE_CURVE || kind == NODE_PAINT)) {
        const Line mark = find_mark(graph, index, kind == NODE_AXIS ? index : NO_NODE);
        const Canvas canvas = find_canvas(graph);
        const double right = canvas.width / 2.0, down = canvas.height / 2.0;
        marks[search.count++] = (Line){point_move(mark.from, right, down), point_move(mark.to, right, down),
            point_move(mark.down, right, down)};
    }
    return search.count;
}
