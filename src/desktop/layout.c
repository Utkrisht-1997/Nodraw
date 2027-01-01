// SPDX-License-Identifier: GPL-3.0-or-later
#include "layout.h"

#include "settings.h"
#include "surface.h"

#include <stddef.h>

#define MARGIN 24
#define COLUMN_GAP 38
#define ROW_GAP 32

bool has_own_shades(const Node *node)
{
    return (node->kind == NODE_COLORIZE && node->settings[0] == COLORIZE_CUSTOM)
        || (node->kind == NODE_MATERIAL && node->settings[0] == MATERIAL_CUSTOM);
}

int setting_count(const Node *node)
{
    const NodeKind kind = node->kind;
    // The number of a painting says nothing.
    if (kind == NODE_PAINT) {
        return 1;
    }
    // Only spots have a color.
    if (kind == NODE_NOISE && node->settings[0] != 2) {
        return 5;
    }
    // A single picture has no speed.
    if (kind == NODE_OUTPUT && node->settings[2] == KIND_FONT) {
        return 3;
    }
    if (kind == NODE_OUTPUT && (node->settings[3] == 1 || node->settings[2] == KIND_PANEL)) {
        return 4;
    }
    // A round one has no direction.
    if (kind == NODE_GRADIENT && node->settings[0] == 1) {
        return 6;
    }
    // The axis says where to mirror, instead of the direction.
    if (kind == NODE_MIRROR && node->inputs[1] != NO_NODE) {
        return 0;
    }
    // For Rotate, it is the point, so only the degrees are left.
    if (kind == NODE_ROTATE && node->inputs[1] != NO_NODE) {
        return 1;
    }
    if (kind == NODE_BEND && node->inputs[1] != NO_NODE) {
        return 2;
    }
    int count = 0;
    while (count < NODE_MAX_SETTINGS && node_info(kind)->settings[count].name != NULL) {
        count++;
    }
    while (graph_first_shade(kind) >= 0 && !setting_is_used(node, count - 1)) {
        count--;
    }
    return count;
}

// Setting is seen from the first color. The two numbers of shades have buttons instead.
static bool is_shade_used(const Node *node, int setting)
{
    const double *colors = node->settings + graph_first_shade(node->kind);
    for (int i = -(int)colors[RAMP_DARKS]; i <= (int)colors[RAMP_LIGHTS]; i++) {
        if (setting == ramp_setting(i)) {
            return true;
        }
    }
    return setting == RAMP_SHINE || setting == RAMP_EDGES || (setting == RAMP_WIDTH && colors[RAMP_EDGES] == 1);
}

bool setting_is_used(const Node *node, int setting)
{
    const int first = graph_first_shade(node->kind);
    if (first >= 0 && setting >= first) {
        // Plain has a color, but no shades.
        const bool plain = node->kind == NODE_COLORIZE && node->settings[0] > COLORIZE_CUSTOM;
        return has_own_shades(node) ? is_shade_used(node, setting - first) : plain && setting == first;
    }
    // A filled one has no width of its own.
    if (node->kind == NODE_CURVE && node->settings[0] == 2 && (setting == 3 || setting == 4)) {
        return false;
    }
    if (node->kind != NODE_MATERIAL) {
        return setting == 0 && first >= 0 ? true : setting < setting_count(node);
    }
    // Flat and ridge have no size, and only a custom surface has heights. Choice 0 has nothing.
    return setting < 2                ? true
        : setting >= FIRST_HEIGHT     ? node->settings[1] > SURFACE_BEVEL + 1
                                      : node->settings[1] > SURFACE_RIDGE + 1;
}

int dot_count(const Node *node)
{
    const int most = node_info(node->kind)->input_count;
    if (node->kind != NODE_COMBINE) {
        return most;
    }
    int used = most;
    while (used > 0 && node->inputs[used - 1] == NO_NODE) {
        used--;
    }
    // Two at the start, because combining one object makes no sense.
    return used == 0 ? 2 : used < most ? used + 1 : most;
}

static int larger(int a, int b)
{
    return a > b ? a : b;
}

static bool has_pictures = true;

void layout_set_pictures(bool shown)
{
    has_pictures = shown;
}

// The names in a Combine box and its eyes need the whole width.
static bool is_below(const Node *node, int dots)
{
    return node->kind == NODE_COMBINE || dots > 3;
}

static double find_box_height(const Node *node, int dots)
{
    const int rows = dots * ROW_HEIGHT + 10, picture = PICTURE_SIZE + 8;
    // An axis is never drawn.
    if (!has_pictures || node->kind == NODE_AXIS) {
        return TITLE_HEIGHT + rows;
    }
    return TITLE_HEIGHT + (is_below(node, dots) ? rows + picture - 4 : larger(rows, picture));
}

double box_height(const Node *node)
{
    return find_box_height(node, dot_count(node));
}

int count_dots(const Graph *graph, int box)
{
    int count = dot_count(&graph->nodes[box]), node, input;
    while (graph->nodes[box].kind == NODE_GROUP && graph_group_dot(graph, box, count, &node, &input)) {
        count++;
    }
    return count;
}

bool setting_is_showable(const Node *node, int setting)
{
    const bool height = node->kind == NODE_MATERIAL && setting >= FIRST_HEIGHT && setting < MATERIAL_COLORS;
    return !height && setting_is_used(node, setting);
}

bool find_shown(const Graph *graph, int box, int number, int *node, int *setting)
{
    for (int i = 0; i < graph->count * NODE_MAX_SETTINGS; i++) {
        *node = i / NODE_MAX_SETTINGS;
        *setting = i % NODE_MAX_SETTINGS;
        const Node *owner = &graph->nodes[*node];
        if (owner->group == box && owner->shown[*setting] && setting_is_showable(owner, *setting) && number-- == 0) {
            return true;
        }
    }
    return false;
}

double find_height(const Graph *graph, int box)
{
    const Node *node = &graph->nodes[box];
    // A group without dots still needs a body to double-click on.
    return find_box_height(node, larger(count_dots(graph, box), node->kind == NODE_GROUP ? 1 : 0));
}

bool find_picture_place(const Graph *graph, int box, Point *place)
{
    const Node *node = &graph->nodes[box];
    const int dots = count_dots(graph, box);
    const bool middle = dots == 0 || is_below(node, dots);
    *place = (Point){middle ? (BOX_WIDTH - PICTURE_SIZE) / 2 : BOX_WIDTH - PICTURE_SIZE - 6,
        find_height(graph, box) - PICTURE_SIZE - 4};
    return has_pictures && node->kind != NODE_AXIS;
}

// Finds the columns inside of a group. Another group in it is a single box, whose contents need and
// give what it does. Returns the number of columns.
static int find_columns(const Graph *graph, int group, int columns[GRAPH_MAX_NODES])
{
    int order[GRAPH_MAX_NODES];
    if (!graph_order(graph, order)) {
        return 0;
    }
    int count = 0;
    for (int i = 0; i < graph->count; i++) {
        const int box = graph_box(graph, order[i], group);
        for (int j = 0; j < NODE_MAX_INPUTS && box != NO_NODE; j++) {
            const int input = graph_box(graph, graph->nodes[order[i]].inputs[j], group);
            if (input != NO_NODE && input != box) {
                columns[box] = larger(columns[box], columns[input] + 1);
            }
        }
        count = box == NO_NODE ? count : larger(count, columns[box] + 1);
    }

    // Moves nodes right, next to the first node that uses them. A palette would
    // otherwise be at the far left. Backwards, so that users are placed first.
    int limits[GRAPH_MAX_NODES];
    for (int i = 0; i < graph->count; i++) {
        limits[i] = count;
    }
    for (int i = graph->count - 1; i >= 0; i--) {
        const int box = graph_box(graph, order[i], group);
        if (box != NO_NODE && limits[box] < count) {
            columns[box] = limits[box];
        }
        for (int j = 0; j < NODE_MAX_INPUTS && box != NO_NODE; j++) {
            const int input = graph_box(graph, graph->nodes[order[i]].inputs[j], group);
            if (input != NO_NODE && input != box && columns[box] - 1 < limits[input]) {
                limits[input] = columns[box] - 1;
            }
        }
    }
    return count;
}

static Point layout_group(const Graph *graph, int group, Point places[GRAPH_MAX_NODES])
{
    int columns[GRAPH_MAX_NODES] = {0};
    double heights[GRAPH_MAX_NODES] = {0};
    const int count = find_columns(graph, group, columns);
    double tallest = 0;
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].group == group) {
            double *height = &heights[columns[i]];
            places[i].x = MARGIN + columns[i] * (BOX_WIDTH + COLUMN_GAP);
            places[i].y = *height;
            *height += find_height(graph, i) + ROW_GAP;
            tallest = *height > tallest ? *height : tallest;
        }
    }
    // Puts the middle of every column at the same height.
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].group == group) {
            places[i].y += MARGIN + (tallest - heights[columns[i]]) / 2;
        }
    }
    return (Point){2 * MARGIN + count * (BOX_WIDTH + COLUMN_GAP) - COLUMN_GAP, 2 * MARGIN + tallest - ROW_GAP};
}

Point layout_nodes(const Graph *graph, Point places[GRAPH_MAX_NODES])
{
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].kind == NODE_GROUP) {
            layout_group(graph, i, places);
        }
    }
    return layout_group(graph, NO_NODE, places);
}
