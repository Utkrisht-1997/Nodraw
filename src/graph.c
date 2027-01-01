// SPDX-License-Identifier: GPL-3.0-or-later
#include "graph.h"

#include "part.h"

#include <stdio.h>
#include <string.h>

static const char *const painted_colors[] = {"As painted", "With light", NULL};
static const char *const palettes[] = {"Classic", "Fire", "Custom", "Plain", NULL};
static const char *const ends[] = {"Top", "Bottom", "Left", "Right", NULL};
static const char *const lights[] = {"From top left", "From top", "From top right", "From right", "From bottom right",
    "From bottom", "From bottom left", "From left", "From the front", NULL};
static const char *const sides[] = {"Below moves", "Above moves", "Right moves", "Left moves", NULL};
static const char *const ways[] = {"Both ways", "Left and right", "Up and down", NULL};
static const char *const top_edges[] = {"Top bends", "Top flat", NULL};
static const char *const right_edges[] = {"Right bends", "Right flat", NULL};
static const char *const bottom_edges[] = {"Bottom bends", "Bottom flat", NULL};
static const char *const left_edges[] = {"Left bends", "Left flat", NULL};
static const char *const noises[] = {"Shades", "Bumps", "Color", "Edges", NULL};
static const char *const kinds[] = {"Single picture", "Tile", "Tile sideways", "Tile up and down", "Panel", "Font",
    NULL};
static const char *const curves[] = {"Line", "Line with flat ends", "Filled", NULL};
static const char *const gradients[] = {"Straight", "Round", NULL};
static const char *const gradient_edges[] = {"Clear edges", "Checkered", NULL};
static const char *const endings[] = {"Repeats", "Stops at the end", NULL};
static const char *const shades[] = {"Four levels", "Eight levels", NULL};
static const char *const turnings[] = {"Copies turn", "Copies stay upright", NULL};
static const char *const directions[] = {"Left and right", "Up and down", NULL};

// After the first choice, these have the same order as Material and SurfaceKind.
static const char *const materials[] = {"Keep material", "Steel", "Gold", "Leather",
    "Wood", "Stone", "Glass", "Cloth", "Leaf", "Custom", NULL};
static const char *const shape_surfaces[] = {"Round", "Flat", NULL};
static const char *const surfaces[] = {"Keep surface", "Flat", "Ridge", "Round", "Bevel", "Custom", NULL};

#define SHADE_INFO(name) {name, -1, -1, 0xFFFFFF, NULL, true}
// A color with its shades, in the order of ramp.h. A file without the two numbers has two dark ones and a light one.
#define RAMP_INFOS {"Color", 0x9646BE, 0, 0xFFFFFF, NULL, true}, \
    SHADE_INFO("Dark 2"), SHADE_INFO("Dark 1"), SHADE_INFO("Light 1"), {"Shine", 0, 0, 100, NULL, false, true}, \
    {"Dark shades", 2, 0, RAMP_MOST}, {"Light shades", 1, 0, RAMP_MOST}, \
    SHADE_INFO("Dark 3"), SHADE_INFO("Dark 4"), SHADE_INFO("Dark 5"), SHADE_INFO("Dark 6"), SHADE_INFO("Dark 7"), \
    SHADE_INFO("Dark 8"), SHADE_INFO("Light 2"), SHADE_INFO("Light 3"), SHADE_INFO("Light 4"), \
    SHADE_INFO("Light 5"), SHADE_INFO("Light 6"), SHADE_INFO("Light 7"), SHADE_INFO("Light 8"), \
    {"Edges", 0, 0, 1, gradient_edges}, {"Width", 50, 10, 100, NULL, false, true}

static const NodeInfo infos[NODE_KIND_COUNT] = {
    [NODE_RECTANGLE] = {"Rectangle", VALUE_PART, 0, {0},
        {{"Width", 16, 1, 1024}, {"Height", 10, 1, 1024}, {"Thickness", 0, 0, 32, NULL, false, false, "full"},
            {"Surface", SHAPE_ROUND, 0, 1, shape_surfaces}}},
    [NODE_ELLIPSE] = {"Ellipse", VALUE_PART, 0, {0},
        {{"Width", 16, 1, 1024}, {"Height", 16, 1, 1024}, {"Thickness", 0, 0, 32, NULL, false, false, "full"},
            {"Surface", SHAPE_ROUND, 0, 1, shape_surfaces}}},
    [NODE_POLYGON] = {"Polygon", VALUE_PART, 0, {0},
        {{"Width", 16, 1, 1024}, {"Height", 16, 1, 1024}, {"Corners", 6, 3, 12}, {"Star", 0, 0, 0.9},
            {"Thickness", 0, 0, 32, NULL, false, false, "full"},
            {"Surface", SHAPE_ROUND, 0, 1, shape_surfaces}}},
    [NODE_CURVE] = {"Curve", VALUE_PART, 0, {0},
        {{"Kind", 0, 0, 2, curves}, {"Smooth", 100, 0, 100, NULL, false, true},
            {"Thickness", 0, 0, 32, NULL, false, false, "full"}, {"Width", 4, 1, 256},
            {"End width", 4, 0, 256, NULL, false, false, "pointed"},
            {"Surface", SHAPE_ROUND, 0, 1, shape_surfaces}}},
    // All its inputs are parts, because VALUE_PART is 0.
    [NODE_TEXT] = {"Text", VALUE_PART, 0, {0},
        {{"Text", .text = true}, {"Size", 1, 1, 16}, {"Spacing", 1, 0, 16}}},
    [NODE_PAINT] = {"Paint", VALUE_PART, 0, {0},
        // More than that wouldn't be exact in a key.
        {{"Colors", 0, 0, 1, painted_colors}, {"Painting", 0, 0, 16000000, .painting = true}}},
    [NODE_COMBINE] = {"Combine", VALUE_OBJECT, NODE_MAX_INPUTS, {VALUE_PART}},
    // The second one may be empty, so that the picture stays while you are still connecting.
    [NODE_CUT] = {"Cut", VALUE_OBJECT, 2, {VALUE_OBJECT, VALUE_PART}},
    [NODE_LAYER] = {"Layer", VALUE_OBJECT, 1, {VALUE_OBJECT}},
    [NODE_MOVE] = {"Move", VALUE_OBJECT, 1, {VALUE_OBJECT}, {{"Right", 0, -1024, 1024}, {"Down", 0, -1024, 1024}}},
    [NODE_CENTER] = {"Center", VALUE_OBJECT, 1, {VALUE_OBJECT}, {{"Direction", 0, 0, 2, ways}}},
    [NODE_ROTATE] = {"Rotate", VALUE_OBJECT, 2, {VALUE_OBJECT, VALUE_AXIS},
        {{"Degrees", 45, -360, 360}, {"Point right", 0, -1024, 1024}, {"Point down", 0, -1024, 1024}}},
    // Around an upright line through the middle, unless there is an axis.
    [NODE_BEND] = {"Bend", VALUE_OBJECT, 2, {VALUE_OBJECT, VALUE_AXIS},
        {{"Degrees", 45, -180, 180}, {"Side", 0, 0, 3, sides}, {"Point right", 0, -1024, 1024},
            {"Point down", 0, -1024, 1024}}},
    [NODE_ROTATE_3D] = {"Rotate 3D", VALUE_OBJECT, 2, {VALUE_OBJECT, VALUE_AXIS},
        {{"Degrees", 45, -360, 360}, {"Depth", 1, 1, 64}}},
    [NODE_SCALE] = {"Scale", VALUE_OBJECT, 1, {VALUE_OBJECT},
        {{"Size", 100, 10, 1000, NULL, false, true}, {"Width", 100, 10, 1000, NULL, false, true},
            {"Height", 100, 10, 1000, NULL, false, true}}},
    [NODE_MIRROR] = {"Mirror", VALUE_OBJECT, 2, {VALUE_OBJECT, VALUE_AXIS}, {{"Direction", 0, 0, 1, directions}}},
    [NODE_TAPER] = {"Taper", VALUE_OBJECT, 1, {VALUE_OBJECT},
        {{"Amount", 50, 0, 100, NULL, false, true}, {"Length", 100, 1, 100, NULL, false, true},
            {"Narrow end", 0, 0, 3, ends}}},
    [NODE_REPEAT] = {"Repeat", VALUE_OBJECT, 1, {VALUE_OBJECT},
        {{"Columns", 3, 1, 64}, {"Rows", 1, 1, 64}, {"Right", 16, -1024, 1024}, {"Down", 16, -1024, 1024},
            {"Shift", 0, -1024, 1024}, {"Scatter", 0, 0, 1024},
            {"Seed", 1, 0, 9999, NULL, false, false, "all the same"}}},
    [NODE_RING] = {"Ring", VALUE_OBJECT, 2, {VALUE_OBJECT, VALUE_AXIS},
        {{"Copies", 6, 1, 64}, {"Distance", 8, 0, 1024}, {"Degrees", 0, -360, 360}, {"Turning", 0, 0, 1, turnings}}},
    // At 0 degrees, the line goes straight up.
    [NODE_AXIS] = {"Axis", VALUE_AXIS, 0, {0},
        {{"Point right", 0, -1024, 1024}, {"Point down", 0, -1024, 1024}, {"Degrees", 0, -360, 360}}},
    [NODE_MATERIAL] = {"Material", VALUE_OBJECT, 1, {VALUE_OBJECT},
        {{"Material", 2, 0, MATERIAL_CUSTOM, materials}, {"Surface", 0, 0, 5, surfaces}, {"Size", 4, 1, 32},
            {"Edge", 0, 0, 100, NULL, false, true}, {"Near edge", 75, 0, 100, NULL, false, true},
            {"Near middle", 94, 0, 100, NULL, false, true}, {"Middle", 100, 0, 100, NULL, false, true},
            [MATERIAL_COLORS] = RAMP_INFOS}},
    [NODE_EDGES] = {"Edges", VALUE_OBJECT, 1, {VALUE_OBJECT},
        {{"Top", 0, 0, 1, top_edges}, {"Right", 0, 0, 1, right_edges}, {"Bottom", 1, 0, 1, bottom_edges},
            {"Left", 0, 0, 1, left_edges}}},
    [NODE_NOISE] = {"Noise", VALUE_OBJECT, 1, {VALUE_OBJECT},
        {{"Changes", 0, 0, 3, noises}, {"Amount", 50, 0, 100, NULL, false, true}, {"Width", 4, 1, 64},
            {"Height", 4, 1, 64}, {"Seed", 1, 0, 9999},
            {"Color", 0xE84C5A, 0, 0xFFFFFF, NULL, true}}},
    [NODE_COLORIZE] = {"Colorize", VALUE_OBJECT, 1, {VALUE_OBJECT},
        {{"Palette", 1, 0, 3, palettes}, RAMP_INFOS}},
    [NODE_GRADIENT] = {"Gradient", VALUE_OBJECT, 1, {VALUE_OBJECT},
        {{"Kind", 0, 0, 1, gradients}, {"Start", 0x3B5DC9, 0, 0xFFFFFF, NULL, true},
            {"Middle", -1, -1, 0xFFFFFF, NULL, true}, {"End", 0xF4B41B, 0, 0xFFFFFF, NULL, true}, {"Steps", 6, 2, 16},
            {"Edges", 0, 0, 1, gradient_edges}, {"Degrees", 0, -360, 360}}},
    [NODE_SHADE] = {"Shade", VALUE_OBJECT, 1, {VALUE_OBJECT}, 
        {{"Light", 0, 0, 8, lights}, {"Together", 0, 0, 100, NULL, false, true},
            {"Shadows", 0, 0, 16}, {"Raised", 0, 0, 32}}},
    [NODE_OUTLINE] = {"Outline", VALUE_OBJECT, 1, {VALUE_OBJECT}, {{"Color", 0x181425, 0, 0xFFFFFF, NULL, true}}},
    // Only the ground is needed. The borders are parts, so that they can be empty.
    [NODE_TILESET] = {"Tileset", VALUE_IMAGE, 5, {VALUE_OBJECT, VALUE_PART, VALUE_PART, VALUE_PART, VALUE_PART},
        {{"Corners", 4, 0, 64}}},
    [NODE_OUTPUT] = {"Output", VALUE_IMAGE, 1, {VALUE_IMAGE},
        {{"Width", 32, 8, 1024}, {"Height", 32, 8, 1024}, {"Kind", 0, 0, 5, kinds}, {"Frames", 1, 1, 64},
            {"Speed", 8, 1, 60}, {"Ending", 0, 0, 1, endings}, {"Shades", 0, 0, 1, shades}}},
    [NODE_GROUP] = {"Group", VALUE_OBJECT, 0, {0}},
};

const NodeInfo *node_info(NodeKind kind)
{
    return &infos[kind];
}

// Graph files have no spaces in names, so a _ means the same.
static char plain(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c == '_' ? ' ' : c;
}

bool graph_is_same_name(const char *a, const char *b)
{
    while (*a != '\0' && plain(*a) == plain(*b)) {
        a++;
        b++;
    }
    return plain(*a) == plain(*b);
}

static bool is_name(const char *name)
{
    const size_t length = strlen(name);
    if (length == 0 || length >= NODE_NAME_SIZE || name[0] == ' ' || name[length - 1] == ' ') {
        return false;
    }
    for (size_t i = 0; i < length; i++) {
        const char c = plain(name[i]);
        if (!((c >= 'a' && c <= 'z') || c == ' ' || (i > 0 && c >= '0' && c <= '9'))) {
            return false;
        }
    }
    return true;
}

bool graph_rename(Graph *graph, int index, const char *name)
{
    if (index < 0 || index >= graph->count || !is_name(name)) {
        return false;
    }
    for (int i = 0; i < graph->count; i++) {
        const bool together = graph->nodes[i].group == graph->nodes[index].group;
        if (i != index && together && graph_is_same_name(graph->nodes[i].name, name)) {
            return false;
        }
    }
    // The name may be the node's own, which strcpy doesn't allow.
    memmove(graph->nodes[index].name, name, strlen(name) + 1);
    return true;
}

// If another node of its group has the same name, this one gets a number, or a higher one.
static void make_unique(Graph *graph, int index)
{
    char base[NODE_NAME_SIZE], name[NODE_NAME_SIZE + 12];
    snprintf(base, sizeof(base), "%s", graph->nodes[index].name);
    size_t length = strlen(base);
    while (length > 1 && base[length - 1] >= '0' && base[length - 1] <= '9') {
        length--;
    }
    // Only a number after a space was added here. Also leaves room for a new one.
    length = base[length - 1] == ' ' ? length - 1 : strlen(base);
    base[length < NODE_NAME_SIZE - 5 ? length : NODE_NAME_SIZE - 5] = '\0';
    snprintf(name, sizeof(name), "%s", graph->nodes[index].name);
    for (int number = 2; !graph_rename(graph, index, name); number++) {
        snprintf(name, sizeof(name), "%s %d", base, number);
    }
}

void graph_put(Graph *graph, int index, int group, const char *name)
{
    graph->nodes[index].group = group;
    // The name may be the node's own.
    memmove(graph->nodes[index].name, name, strlen(name) + 1);
    make_unique(graph, index);
}

int graph_first_shade(NodeKind kind)
{
    return kind == NODE_COLORIZE ? COLORIZE_COLORS : kind == NODE_MATERIAL ? MATERIAL_COLORS : -1;
}

static int to_number(Color color)
{
    return color.r * 65536 + color.g * 256 + color.b;
}

void graph_add_shade(Node *node, bool light)
{
    double *colors = node->settings + graph_first_shade(node->kind);
    double *count = &colors[light ? RAMP_LIGHTS : RAMP_DARKS];
    if (*count >= RAMP_MOST) {
        return;
    }
    const Ramp ramp = ramp_make(colors);
    const int way = light ? 1 : -1;
    bool chosen = false;
    for (int i = 1; i <= *count; i++) {
        chosen = chosen || colors[ramp_setting(way * i)] >= 0;
    }
    // Nodraw spreads those that it makes. But next to a chosen one, the new one must still be darker or brighter.
    Color next[PALETTE_SHADES];
    color_shades(ramp.colors[light ? ramp.darks + ramp.lights : 0], next);
    *count += 1;
    colors[ramp_setting(way * (int)*count)] = chosen ? to_number(next[light ? 3 : 1]) : -1;
}

void graph_remove_shade(Node *node, int shade)
{
    const int first = graph_first_shade(node->kind), way = shade > 0 ? 1 : -1;
    double *count = &node->settings[first + (shade > 0 ? RAMP_LIGHTS : RAMP_DARKS)];
    // Those further out move closer, with everything that belongs to them.
    for (int i = shade; i * way <= *count; i += way) {
        const int here = first + ramp_setting(i), next = i * way < *count ? first + ramp_setting(i + way) : -1;
        node->settings[here] = next >= 0 ? node->settings[next] : -1;
        node->ranges[here] = next >= 0 ? node->ranges[next] : (Range){0};
        for (int j = node->key_count - 1; i == shade && j >= 0; j--) {
            if (node->keys[j].setting == here) {
                node->key_count--;
                memmove(&node->keys[j], &node->keys[j + 1], (size_t)(node->key_count - j) * sizeof(Key));
            }
        }
        for (int j = 0; next >= 0 && j < node->key_count; j++) {
            node->keys[j].setting = (short)(node->keys[j].setting == next ? here : node->keys[j].setting);
        }
    }
    *count -= 1;
}

int graph_shape_surface(NodeKind kind)
{
    const SettingInfo *settings = node_info(kind)->settings;
    for (int i = 0; i < NODE_MAX_SETTINGS; i++) {
        if (settings[i].choices == shape_surfaces) {
            return i;
        }
    }
    return -1;
}

int graph_add(Graph *graph, NodeKind kind)
{
    if (graph->count >= GRAPH_MAX_NODES) {
        return NO_NODE;
    }
    Node *node = &graph->nodes[graph->count];
    *node = (Node){.kind = kind, .group = NO_NODE, .result = NO_NODE, .original = NO_NODE};
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        node->inputs[i] = NO_NODE;
    }
    for (int i = 0; i < NODE_MAX_SETTINGS; i++) {
        node->settings[i] = node_info(kind)->settings[i].start;
    }
    if (kind == NODE_CURVE) {
        node->points[0].place = (Point){-9, 5};
        node->points[1].place = (Point){0, -5};
        node->points[2].place = (Point){9, 5};
        node->point_count = 3;
    }
    if (kind == NODE_TEXT) {
        snprintf(node->text, sizeof(node->text), "Text");
    }
    graph->count++;
    snprintf(node->name, sizeof(node->name), "%s", node_info(kind)->name);
    make_unique(graph, graph->count - 1);
    return graph->count - 1;
}

static bool has_node(const Graph *graph, int index)
{
    return index >= 0 && index < graph->count;
}

bool graph_set(Graph *graph, int index, int setting, double value)
{
    if (!has_node(graph, index) || setting < 0 || setting >= NODE_MAX_SETTINGS) {
        return false;
    }
    Node *node = &graph->nodes[index];
    const SettingInfo *info = &node_info(node->kind)->settings[setting];
    // Written this way round, this also refuses NaN, which fails every comparison.
    if (info->name == NULL || !(value >= info->min && value <= info->max)) {
        return false;
    }
    node->settings[setting] = value;
    return true;
}

static bool fits(ValueType from, ValueType to)
{
    // A part is an object with a single layer, so these two fit both ways.
    return (from == VALUE_AXIS) == (to == VALUE_AXIS) && (from != VALUE_IMAGE || to == VALUE_IMAGE);
}

bool graph_connect(Graph *graph, int from, int to, int input)
{
    if (!has_node(graph, from) || !has_node(graph, to) || graph->nodes[from].kind == NODE_GROUP) {
        return false;
    }
    const NodeInfo *source = node_info(graph->nodes[from].kind);
    const NodeInfo *target = node_info(graph->nodes[to].kind);
    if (input < 0 || input >= target->input_count || !fits(source->output, target->inputs[input])) {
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

bool graph_set_line(Graph *graph, int from, int to, int input)
{
    if (!has_node(graph, to) || input < 0 || input >= NODE_MAX_INPUTS) {
        return false;
    }
    Node *node = &graph->nodes[to];
    const int before = node->inputs[input];
    if (from == NO_NODE) {
        node->inputs[input] = NO_NODE;
    } else if (!graph_connect(graph, from, to, input)) {
        return false;
    }
    if (from != NO_NODE && before != from) {
        node->hidden_inputs[input] = false;
        // An exchanged object stays attached, but not one at a dot that was free.
        node->attached[input] = before == NO_NODE ? (Attachment){0} : node->attached[input];
    }
    return true;
}

bool graph_attach(Graph *graph, int index, int input, Attachment attachment)
{
    if (!has_node(graph, index) || graph->nodes[index].kind != NODE_COMBINE || input < 0 || input >= NODE_MAX_INPUTS
        || attachment.to < 0 || attachment.to >= NODE_MAX_INPUTS) {
        return false;
    }
    Node *node = &graph->nodes[index];
    const bool missing = node->inputs[input] == NO_NODE || node->inputs[attachment.to] == NO_NODE;
    if (missing && attachment.side != SIDE_NONE) {
        return false;
    }
    // There was no loop before, so a new one must lead back to this input.
    const Attachment *next = &attachment;
    while (next->side != SIDE_NONE) {
        if (next->to == input) {
            return false;
        }
        next = &node->attached[next->to];
    }
    node->attached[input] = attachment;
    return true;
}

bool graph_move_input(Graph *graph, int index, int from, int to)
{
    const int count = has_node(graph, index) ? node_info(graph->nodes[index].kind)->input_count : 0;
    if (from < 0 || from >= count || to < 0 || to >= count) {
        return false;
    }
    int *inputs = graph->nodes[index].inputs;
    Attachment *attached = graph->nodes[index].attached;
    const Attachment moved_attached = attached[from];
    bool *hidden = graph->nodes[index].hidden_inputs;
    const bool moved_hidden = hidden[from];
    const int moved = inputs[from], step = from < to ? 1 : -1;
    for (int i = from; i != to; i += step) {
        inputs[i] = inputs[i + step];
        hidden[i] = hidden[i + step];
        attached[i] = attached[i + step];
    }
    inputs[to] = moved;
    hidden[to] = moved_hidden;
    attached[to] = moved_attached;
    // Everything stays attached to the same objects, which have new numbers now.
    for (int i = 0; i < count; i++) {
        int *other = &attached[i].to;
        const bool between = (*other - from) * step > 0 && (to - *other) * step >= 0;
        *other = *other == from ? to : between ? *other - step : *other;
    }
    return true;
}

bool graph_is_marked(const Graph *graph, int index, const bool marked[GRAPH_MAX_NODES])
{
    while (index != NO_NODE && !marked[index]) {
        index = graph->nodes[index].group;
    }
    return index != NO_NODE;
}

// Counts the chosen nodes whose result is needed by others, or not at all. Last is one of these
// results, if possible one that is needed.
static int count_results(const Graph *graph, const bool chosen[GRAPH_MAX_NODES], int *last)
{
    int count = 0;
    *last = NO_NODE;
    for (int i = 0; i < graph->count; i++) {
        const int result = chosen[i] ? graph_result(graph, i) : NO_NODE;
        bool inside = false, outside = false;
        for (int j = 0; j < graph->count * NODE_MAX_INPUTS && result != NO_NODE; j++) {
            const int user = j / NODE_MAX_INPUTS;
            if (graph->nodes[user].inputs[j % NODE_MAX_INPUTS] == result) {
                const bool is_chosen = graph_is_marked(graph, user, chosen);
                // What a group does with its own result doesn't count.
                inside = inside || (is_chosen && graph_box(graph, user, graph->nodes[i].group) != i);
                outside = outside || !is_chosen;
            }
        }
        if (result != NO_NODE && (outside || !inside)) {
            count++;
            *last = outside || *last == NO_NODE ? result : *last;
        }
    }
    return count;
}

int graph_group(Graph *graph, const bool chosen[GRAPH_MAX_NODES], char *reason, size_t size)
{
    int first = NO_NODE, last;
    for (int i = graph->count - 1; i >= 0; i--) {
        first = chosen[i] ? i : first;
        if (chosen[i] && graph->nodes[i].kind == NODE_OUTPUT) {
            snprintf(reason, size, "Output must stay outside, because it shows the picture.");
            return NO_NODE;
        }
    }
    const int results = count_results(graph, chosen, &last);
    if (results != 1) {
        snprintf(reason, size, "A node has one result, but these have %d. Put them together with Combine first.",
            results);
        return NO_NODE;
    }
    const int outer = graph->nodes[first].group, group = graph_add(graph, NODE_GROUP);
    if (group == NO_NODE) {
        snprintf(reason, size, "There can't be more than %d nodes.", GRAPH_MAX_NODES);
        return NO_NODE;
    }
    for (int i = 0; i < group * NODE_MAX_INPUTS; i++) {
        const int source = graph->nodes[i / NODE_MAX_INPUTS].inputs[i % NODE_MAX_INPUTS];
        if (source != NO_NODE && graph_is_marked(graph, i / NODE_MAX_INPUTS, chosen)
            && !graph_is_marked(graph, source, chosen)) {
            graph->nodes[i / NODE_MAX_INPUTS].open[i % NODE_MAX_INPUTS] = true;
        }
    }
    for (int i = 0; i < group; i++) {
        graph->nodes[i].group = chosen[i] ? group : graph->nodes[i].group;
    }
    graph_put(graph, group, outer, node_info(NODE_GROUP)->name);
    graph->nodes[group].result = last;
    return group;
}

int graph_box(const Graph *graph, int index, int group)
{
    while (index != NO_NODE && graph->nodes[index].group != group) {
        index = graph->nodes[index].group;
    }
    return index;
}

bool graph_group_dot(const Graph *graph, int group, int dot, int *node, int *input)
{
    bool marked[GRAPH_MAX_NODES] = {false};
    marked[group] = true;
    for (int i = 0; i < graph->count * NODE_MAX_INPUTS; i++) {
        *node = i / NODE_MAX_INPUTS;
        *input = i % NODE_MAX_INPUTS;
        // Asked first and only once for each node, because most of them are somewhere else.
        if (*input == 0 && !graph_is_marked(graph, *node, marked)) {
            i += NODE_MAX_INPUTS - 1;
            continue;
        }
        const Node *owner = &graph->nodes[*node];
        const int source = owner->inputs[*input];
        const NodeInfo *info = node_info(owner->kind);
        // Combine always has free inputs, and most nodes need no axis, so those say nothing.
        const bool spare = owner->kind == NODE_COMBINE || info->inputs[*input] == VALUE_AXIS;
        const bool free = spare ? owner->open[*input] : *input < info->input_count;
        if ((source != NO_NODE || free) && !graph_is_marked(graph, source, marked) && dot-- == 0) {
            return true;
        }
    }
    return false;
}

int graph_result(const Graph *graph, int index)
{
    int result = graph->nodes[index].kind == NODE_GROUP ? graph->nodes[index].result : index;
    if (result == NO_NODE) {
        bool chosen[GRAPH_MAX_NODES];
        for (int i = 0; i < GRAPH_MAX_NODES; i++) {
            chosen[i] = i < graph->count && graph->nodes[i].group == index;
        }
        count_results(graph, chosen, &result);
    }
    return result;
}

bool graph_use_result(Graph *graph, int index, char *reason, size_t size)
{
    const int group = graph->nodes[index].group, before = graph_result(graph, group);
    const int result = graph_result(graph, index);
    snprintf(reason, size, "%s", "");
    // The first round only looks whether all lines can move, the second one moves them.
    for (int i = 0; i < 2 * graph->count * NODE_MAX_INPUTS && before != NO_NODE; i++) {
        const int user = i / NODE_MAX_INPUTS % graph->count, input = i % NODE_MAX_INPUTS;
        if (graph->nodes[user].inputs[input] == before && graph_box(graph, user, group) == NO_NODE) {
            if (!graph_can_connect(graph, result, user, input, reason, size)) {
                return false;
            }
            if (i >= graph->count * NODE_MAX_INPUTS) {
                graph->nodes[user].inputs[input] = result;
            }
        }
    }
    // The groups around this one may have the same result.
    for (int i = graph->nodes[group].group; i != NO_NODE; i = graph->nodes[i].group) {
        graph->nodes[i].result = graph->nodes[i].result == before ? result : graph->nodes[i].result;
    }
    graph->nodes[group].result = result;
    return true;
}

int graph_copy(Graph *to, const Graph *from, int index, bool new_names)
{
    bool marked[GRAPH_MAX_NODES] = {false};
    int copies[GRAPH_MAX_NODES], count = to->count;
    // Both can be the same graph, which grows here.
    const int all = from->count;
    marked[index] = true;
    for (int i = 0; i < all; i++) {
        copies[i] = graph_is_marked(from, i, marked) ? count++ : NO_NODE;
    }
    if (count > GRAPH_MAX_NODES) {
        return NO_NODE;
    }
    for (int i = 0; i < all; i++) {
        if (copies[i] == NO_NODE) {
            continue;
        }
        Node *node = &to->nodes[copies[i]];
        *node = from->nodes[i];
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            node->inputs[j] = node->inputs[j] == NO_NODE ? NO_NODE : copies[node->inputs[j]];
        }
        node->group = i == index ? NO_NODE : copies[node->group];
        node->result = node->result == NO_NODE ? NO_NODE : copies[node->result];
        to->count++;
        if (new_names) {
            make_unique(to, copies[i]);
        }
    }
    return copies[index];
}

int graph_first_original(const Graph *originals, int original)
{
    while (original != NO_NODE && originals->nodes[original].original != NO_NODE) {
        original = originals->nodes[original].original;
    }
    return original;
}

static bool is_same_value(const Node *a, const Node *b, int setting)
{
    if (setting == OWN_POINTS) {
        bool same = a->point_count == b->point_count;
        for (int i = 0; same && i < a->point_count; i++) {
            const CurvePoint *first = &a->points[i], *second = &b->points[i];
            same = first->place.x == second->place.x && first->place.y == second->place.y
                && first->corner == second->corner;
        }
        return same;
    }
    if (setting < NODE_MAX_SETTINGS) {
        const Range *first = &a->ranges[setting], *second = &b->ranges[setting];
        if (first->on != second->on || (first->on && (first->from != second->from || first->to != second->to))) {
            return false;
        }
    }
    if (setting < NODE_MAX_SETTINGS && node_info(a->kind)->settings[setting].text) {
        return strcmp(a->text, b->text) == 0;
    }
    return setting == OWN_EYE ? a->hidden == b->hidden : a->settings[setting] == b->settings[setting];
}

static void copy_value(Node *to, const Node *from, int setting)
{
    if (setting < NODE_MAX_SETTINGS) {
        to->ranges[setting] = from->ranges[setting];
    }
    if (setting == OWN_POINTS) {
        memcpy(to->points, from->points, sizeof(to->points));
        to->point_count = from->point_count;
    } else if (setting == OWN_EYE) {
        to->hidden = from->hidden;
    } else if (node_info(from->kind)->settings[setting].text) {
        memcpy(to->text, from->text, sizeof(to->text));
    } else {
        to->settings[setting] = from->settings[setting];
    }
}

// Gives a setting to an original, and to all copies of it that don't have their own.
static void change_original(Graph *graph, Graph *originals, int original, int setting, const Node *from)
{
    copy_value(&originals->nodes[original], from, setting);
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].original == original && !graph->nodes[i].own[setting]) {
            copy_value(&graph->nodes[i], from, setting);
        }
    }
    for (int i = 0; i < originals->count; i++) {
        if (originals->nodes[i].original == original && !originals->nodes[i].own[setting]) {
            change_original(graph, originals, i, setting, from);
        }
    }
}

// Returns the original of a node that is inside of this box. In a box inside of that one, the node has
// a nearer original, which isn't meant. NO_NODE if there is none.
static int find_original(const Graph *originals, const Node *node, int box)
{
    int original = node->original;
    while (original != NO_NODE && graph_box(originals, original, box) == NO_NODE) {
        original = originals->nodes[original].original;
    }
    return original;
}

void graph_changed(Graph *graph, Graph *originals, int box, int index, const Node *before, bool modify)
{
    Node *node = &graph->nodes[index];
    int original = NO_NODE;
    if (modify) {
        original = find_original(originals, node, graph_first_original(originals, graph->nodes[box].original));
    }
    for (int i = 0; i < OWN_COUNT; i++) {
        if (!is_same_value(node, before, i)) {
            node->own[i] = original == NO_NODE;
            if (original != NO_NODE) {
                change_original(graph, originals, original, i, node);
            }
        }
    }
}

// Copies the original of what was added into a box, unless it is there already, and links the two.
static Added link_added(Graph *graph, const Graph *originals, Added original, int box, const Added *present)
{
    Added copy = {graph->count, original.size, graph->count + original.root - original.first};
    if (present != NULL) {
        copy = *present;
    } else {
        graph_copy(graph, originals, original.root, graph != originals);
        graph_put(graph, copy.root, box, originals->nodes[original.root].name);
    }
    for (int i = 0; i < copy.size; i++) {
        graph->nodes[copy.first + i].original = original.first + i;
        memset(graph->nodes[copy.first + i].own, 0, sizeof(graph->nodes[0].own));
    }
    return copy;
}

// Puts what was added to an original into all copies of it. The box where the user added it has it.
static void add_to_copies(Graph *graph, Graph *originals, Added original, Added added)
{
    const int box = originals->nodes[original.root].group, count = graph->count, all = originals->count;
    for (int i = 0; i < count; i++) {
        if (graph->nodes[i].original == box) {
            link_added(graph, originals, original, i, graph->nodes[added.root].group == i ? &added : NULL);
        }
    }
    for (int i = 0; i < all; i++) {
        if (originals->nodes[i].original == box) {
            add_to_copies(graph, originals, link_added(originals, originals, original, i, NULL), added);
        }
    }
}

bool graph_add_to_original(Graph *graph, Graph *originals, Added added, char *reason, size_t size)
{
    const int box = graph->nodes[added.root].group;
    const int target = graph_first_original(originals, graph->nodes[box].original);
    int boxes = -1, original_boxes = 0;
    if (target == NO_NODE) {
        return true;
    }
    for (int i = 0; i < graph->count; i++) {
        const bool same = graph_first_original(originals, graph->nodes[i].original) == target;
        if (same && i >= added.first) {
            snprintf(reason, size, "%s would be inside of itself, again and again. Without the tick, it can go here.",
                originals->nodes[target].name);
            return false;
        }
        boxes += same;
    }
    for (int i = 0; i < originals->count; i++) {
        original_boxes += graph_first_original(originals, i) == target;
    }
    if (graph->count + boxes * added.size > GRAPH_MAX_NODES
        || originals->count + original_boxes * added.size > GRAPH_MAX_NODES) {
        snprintf(reason, size, "There is no room to add this to the original and all its copies.");
        return false;
    }
    const Added original = {originals->count, added.size, originals->count + added.root - added.first};
    graph_copy(originals, graph, added.root, false);
    graph_put(originals, original.root, target, graph->nodes[added.root].name);
    add_to_copies(graph, originals, original, added);
    return true;
}

static int get_line(const Graph *graph, int node, int input)
{
    return input == GRAPH_RESULT ? graph_result(graph, node) : graph->nodes[node].inputs[input];
}

static bool set_line(Graph *graph, int from, int node, int input, char *reason, size_t size)
{
    if (input != GRAPH_RESULT) {
        return graph_set_line(graph, from, node, input);
    }
    const int box = from == NO_NODE ? NO_NODE : graph_box(graph, from, node);
    return box != NO_NODE && graph_use_result(graph, box, reason, size);
}

// Returns the copy of an original inside of this box, or NO_NODE.
static int find_copy(const Graph *graph, int original, int box)
{
    for (int i = 0; i < graph->count && original != NO_NODE; i++) {
        if (graph->nodes[i].original == original && graph_box(graph, i, box) != NO_NODE) {
            return i;
        }
    }
    return NO_NODE;
}

// Returns the copy of this box that a node is inside of, or NO_NODE.
static int find_around(const Graph *graph, int index, int box)
{
    while (index != NO_NODE && graph->nodes[index].original != box) {
        index = graph->nodes[index].group;
    }
    return index;
}

// Changes a line in the original box, and in all copies of it that had the same line.
static bool change_line(Graph *graph, Graph *originals, int box, int from, int node, int input)
{
    char reason[160];
    const int before = get_line(originals, node, input);
    if (!set_line(originals, from, node, input, reason, sizeof(reason))) {
        return false;
    }
    for (int i = 0; i < graph->count + originals->count; i++) {
        Graph *owner = i < graph->count ? graph : originals;
        const int copy = i < graph->count ? i : i - graph->count;
        if (owner->nodes[copy].original != node) {
            continue;
        }
        const int around = find_around(owner, copy, box);
        const int same = find_copy(owner, before, around), next = find_copy(owner, from, around);
        // Without one of the two nodes, this box was changed on its own.
        if (around == NO_NODE || get_line(owner, copy, input) != same || (before == NO_NODE) != (same == NO_NODE)
            || (from == NO_NODE) != (next == NO_NODE)) {
            continue;
        }
        if (owner == graph) {
            set_line(graph, next, copy, input, reason, sizeof(reason));
        } else {
            change_line(graph, originals, around, next, copy, input);
        }
    }
    return true;
}

bool graph_line_changed(Graph *graph, Graph *originals, int box, int node, int input, char *reason, size_t size)
{
    const int first = graph_first_original(originals, graph->nodes[box].original);
    if (first == NO_NODE) {
        return true;
    }
    const int from = get_line(graph, node, input);
    const int to = input == GRAPH_RESULT ? first : find_original(originals, &graph->nodes[node], first);
    const int source = from == NO_NODE ? NO_NODE : find_original(originals, &graph->nodes[from], first);
    if (to == NO_NODE || (from != NO_NODE && source == NO_NODE)) {
        snprintf(reason, size, "%s isn't in the original, so this changed only here.",
            graph->nodes[to == NO_NODE ? node : from].name);
        return false;
    }
    if (!change_line(graph, originals, first, source, to, input)) {
        snprintf(reason, size, "This would make a loop in the original, so it changed only here.");
        return false;
    }
    return true;
}

// Stands for an object that a copy or the original doesn't have.
enum { MISSING = -2 };

// Returns the row with this object, or NO_NODE. If there are several, this one comes first.
static int find_row(const Node *node, int source, int first)
{
    int row = node->inputs[first] == source ? first : NODE_MAX_INPUTS - 1;
    while (row >= 0 && node->inputs[row] != source) {
        row--;
    }
    return row;
}

// Does to a node what was done to model. Sources are the objects of model, as this graph has them. With
// before, which is how model was, it returns false if the row was different here.
static bool change_row(Graph *graph, int index, const Node *model, const int sources[NODE_MAX_INPUTS],
    const Node *before, RowChange change)
{
    Node *node = &graph->nodes[index];
    if (change.kind == ROW_MOVED) {
        const int from = change.row_before, to = change.row, step = from < to ? 1 : -1;
        for (int i = from; i != to + step; i += step) {
            if (node->inputs[i] != sources[i == from ? to : i - step]) {
                return false;
            }
        }
        return graph_move_input(graph, index, from, to);
    }
    const int row = find_row(node, sources[change.row], change.row);
    if (row == NO_NODE) {
        return false;
    }
    if (change.kind == ROW_EYE) {
        const bool same = before == NULL || node->hidden_inputs[row] == before->hidden_inputs[change.row];
        node->hidden_inputs[row] = same ? model->hidden_inputs[change.row] : node->hidden_inputs[row];
        return same;
    }
    const Attachment *now = &node->attached[row], *was = before == NULL ? NULL : &before->attached[change.row];
    if (was != NULL && (now->side != was->side || (now->side != SIDE_NONE && (now->distance != was->distance
            || now->shift != was->shift || node->inputs[now->to] != sources[was->to])))) {
        return false;
    }
    Attachment next = model->attached[change.row];
    next.to = next.side == SIDE_NONE ? 0 : find_row(node, sources[next.to], next.to);
    return graph_attach(graph, index, row, next);
}

// Does the same to all copies of a node in the originals. The one the user has changed is done.
static void change_rows(Graph *graph, Graph *originals, int box, int node, const Node *before, RowChange change,
    int done)
{
    for (int i = 0; i < graph->count + originals->count; i++) {
        Graph *owner = i < graph->count ? graph : originals;
        const int copy = i < graph->count ? i : i - graph->count, around = find_around(owner, copy, box);
        if (owner->nodes[copy].original != node || around == NO_NODE || i == done) {
            continue;
        }
        const Node old = owner->nodes[copy], *model = &originals->nodes[node];
        int sources[NODE_MAX_INPUTS];
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            const int source = find_copy(owner, model->inputs[j], around);
            sources[j] = source == NO_NODE && model->inputs[j] != NO_NODE ? MISSING : source;
        }
        if (change_row(owner, copy, model, sources, before, change) && owner == originals) {
            change_rows(graph, originals, around, copy, &old, change, done);
        }
    }
}

bool graph_row_changed(Graph *graph, Graph *originals, int box, int node, RowChange change, char *reason, size_t size)
{
    const int first = graph_first_original(originals, graph->nodes[box].original);
    const Node *model = &graph->nodes[node];
    if (first == NO_NODE) {
        return true;
    }
    const int original = find_original(originals, model, first);
    int sources[NODE_MAX_INPUTS];
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        const int source = model->inputs[i];
        sources[i] = source == NO_NODE ? NO_NODE : find_original(originals, &graph->nodes[source], first);
        sources[i] = source != NO_NODE && sources[i] == NO_NODE ? MISSING : sources[i];
    }
    const Node before = originals->nodes[original == NO_NODE ? 0 : original];
    if (original == NO_NODE || !change_row(originals, original, model, sources, NULL, change)) {
        snprintf(reason, size, "The original has other objects in %s, so this changed only here.", model->name);
        return false;
    }
    change_rows(graph, originals, first, original, &before, change, node);
    return true;
}

void graph_remove(Graph *graph, int index)
{
    if (!has_node(graph, index)) {
        return;
    }
    const int before = graph->nodes[index].inputs[0], outer = graph->nodes[index].group;
    for (int i = outer; i != NO_NODE; i = graph->nodes[i].group) {
        if (graph->nodes[i].result == index) {
            const bool stays = before != NO_NODE && graph_box(graph, before, i) != NO_NODE;
            graph->nodes[i].result = stays ? before : NO_NODE;
        }
    }
    for (int i = 0; i < graph->count; i++) {
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            if (graph->nodes[i].inputs[j] == index) {
                graph->nodes[i].inputs[j] = NO_NODE;
                graph_connect(graph, before, i, j);
            }
        }
    }
    bool moved[GRAPH_MAX_NODES] = {false};
    for (int i = 0; i < graph->count; i++) {
        int *group = &graph->nodes[i].group;
        moved[i - (i > index)] = *group == index;
        *group = *group == index ? outer : *group;
        *group -= *group > index;
        graph->nodes[i].result -= graph->nodes[i].result > index;
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            graph->nodes[i].open[j] = graph->nodes[i].open[j] && *group != NO_NODE;
        }
    }
    graph->count--;
    for (int i = index; i < graph->count; i++) {
        graph->nodes[i] = graph->nodes[i + 1];
    }
    for (int i = 0; i < graph->count; i++) {
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            graph->nodes[i].inputs[j] -= graph->nodes[i].inputs[j] > index;
        }
    }
    for (int i = 0; i < graph->count; i++) {
        if (moved[i]) {
            make_unique(graph, i);
        }
    }
}

// Tells whether a node was made from this original, directly or through other originals.
static bool is_copy(const Graph *originals, const Node *node, int original)
{
    int next = node->original;
    while (next != NO_NODE && next != original) {
        next = originals->nodes[next].original;
    }
    return next != NO_NODE;
}

void graph_mark_copies(const Graph *graph, const Graph *originals, int box, int node, bool in_graph[GRAPH_MAX_NODES],
    bool in_originals[GRAPH_MAX_NODES])
{
    const int first = graph_first_original(originals, graph->nodes[box].original);
    const int original = first == NO_NODE ? NO_NODE : find_original(originals, &graph->nodes[node], first);
    for (int i = 0; i < graph->count && original != NO_NODE; i++) {
        in_graph[i] = in_graph[i] || is_copy(originals, &graph->nodes[i], original);
    }
    for (int i = 0; i < originals->count && original != NO_NODE; i++) {
        in_originals[i] = in_originals[i] || i == original || is_copy(originals, &originals->nodes[i], original);
    }
}

void graph_show_setting(Graph *graph, Graph *originals, int node, int setting, bool shown)
{
    bool in_graph[GRAPH_MAX_NODES] = {false}, in_originals[GRAPH_MAX_NODES] = {false};
    graph_mark_copies(graph, originals, graph->nodes[node].group, node, in_graph, in_originals);
    in_graph[node] = true;
    for (int i = 0; i < GRAPH_MAX_NODES; i++) {
        graph->nodes[i].shown[setting] = in_graph[i] ? shown : graph->nodes[i].shown[setting];
        originals->nodes[i].shown[setting] = in_originals[i] ? shown : originals->nodes[i].shown[setting];
    }
}

void graph_take_place(Graph *graph, int box, int other)
{
    const int from = graph_result(graph, box), to = graph_result(graph, other);
    for (int i = 0; i < graph->count; i++) {
        Node *node = &graph->nodes[i];
        // What is inside of the box goes away with it.
        const bool outside = i != box && graph_box(graph, i, box) == NO_NODE;
        for (int j = 0; outside && from != NO_NODE && j < NODE_MAX_INPUTS; j++) {
            node->inputs[j] = node->inputs[j] == from ? to : node->inputs[j];
        }
        if (outside && from != NO_NODE && node->result == from) {
            node->result = to;
        }
    }
    if (from != NO_NODE && to != NO_NODE) {
        graph->nodes[to].hidden = graph->nodes[from].hidden;
    }
    graph->nodes[other].group = graph->nodes[box].group;
}

void graph_remove_original(Graph *graph, Graph *originals, int index)
{
    const int next = originals->nodes[index].original;
    for (int i = 0; i < graph->count + originals->count; i++) {
        Node *node = i < graph->count ? &graph->nodes[i] : &originals->nodes[i - graph->count];
        node->original = node->original == index ? next : node->original;
        node->original -= node->original > index;
    }
    graph_remove(originals, index);
}

int graph_output(Graph *graph)
{
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].kind == NODE_OUTPUT) {
            return i;
        }
    }
    const int last = graph->count - 1;
    if (last < 0) {
        return NO_NODE;
    }
    const int output = graph_add(graph, NODE_OUTPUT);
    if (output == NO_NODE) {
        // The graph is full, but the last node gives the same picture.
        return last;
    }
    graph_connect(graph, last, output, 0);
    return output;
}

bool graph_can_connect(const Graph *graph, int from, int to, int input, char *reason, size_t size)
{
    static const char *const types[] = {
        [VALUE_PART] = "a part",
        [VALUE_OBJECT] = "an object",
        [VALUE_IMAGE] = "an image",
        [VALUE_AXIS] = "an axis",
    };
    snprintf(reason, size, "%s", "");
    if (!has_node(graph, from) || !has_node(graph, to)) {
        return false;
    }
    const NodeInfo *source = node_info(graph->nodes[from].kind);
    const NodeInfo *target = node_info(graph->nodes[to].kind);
    if (input < 0 || input >= target->input_count) {
        return false;
    }
    if (!fits(source->output, target->inputs[input])) {
        snprintf(reason, size, "%s needs %s here, but %s makes %s.", target->name, types[target->inputs[input]],
            source->name, types[source->output]);
        return false;
    }
    if (from == to) {
        snprintf(reason, size, "%s can't use its own result.", target->name);
        return false;
    }
    // Too big for the stack.
    static Graph copy;
    copy = *graph;
    if (!graph_connect(&copy, from, to, input)) {
        snprintf(reason, size, "This would make a loop, because that %s already uses the result of this %s.",
            source->name, target->name);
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
