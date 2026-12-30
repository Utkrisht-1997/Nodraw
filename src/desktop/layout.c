// SPDX-License-Identifier: GPL-3.0-or-later
#include "layout.h"

#include "surface.h"

#include <stddef.h>

#define MARGIN 24
#define COLUMN_GAP 38
#define ROW_GAP 32

int setting_count(const Node *node)
{
    const NodeKind kind = node->kind;
    // The colors are only for the last palette, Custom.
    if (kind == NODE_COLORIZE && node->settings[0] < node_info(kind)->settings[0].max) {
        return 1;
    }
    // Flat and ridge have no size, and only a custom surface has heights. Choice 0 has nothing.
    if (kind == NODE_MATERIAL && node->settings[1] <= SURFACE_RIDGE + 1) {
        return 2;
    }
    if (kind == NODE_MATERIAL && node->settings[1] <= SURFACE_BEVEL + 1) {
        return 3;
    }
    int count = 0;
    while (count < NODE_MAX_SETTINGS && node_info(kind)->settings[count].name != NULL) {
        count++;
    }
    return count;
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

double box_height(const Node *node)
{
    return TITLE_HEIGHT + (dot_count(node) + setting_count(node)) * ROW_HEIGHT + 10;
}

static int larger(int a, int b)
{
    return a > b ? a : b;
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

// The rows for the dots of a group. Without any, it still has an empty one.
static int group_rows(const Graph *graph, int index)
{
    int count = 0, node, input;
    while (graph->nodes[index].kind == NODE_GROUP && graph_group_dot(graph, index, count, &node, &input)) {
        count++;
    }
    return graph->nodes[index].kind == NODE_GROUP ? larger(count, 1) : 0;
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
            *height += box_height(&graph->nodes[i]) + group_rows(graph, i) * ROW_HEIGHT + ROW_GAP;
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
