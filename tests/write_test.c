// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"
#include "run.h"
#include "write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static bool same_picture(const Graph *a, const Graph *b, bool all)
{
    Image first = {0}, second = {0};
    const bool made = all ? graph_run_all(a, &first) && graph_run_all(b, &second)
                          : graph_run(a, a->count - 1, &first) && graph_run(b, b->count - 1, &second);
    const bool same = made && first.width == second.width
        && memcmp(first.pixels, second.pixels, (size_t)first.width * first.height * sizeof(Color)) == 0;
    image_free(&first);
    image_free(&second);
    return same;
}

// Writes the graph and reads it again.
static bool write_and_read(const Graph *graph, Graph *again)
{
    const char *reason;
    ReadError error = {0};
    char *text = graph_write(graph, &reason);
    const bool read = text != NULL && graph_read(again, text, 0, &error) && again->count == graph->count;
    printf("%s%s\n", text != NULL ? text : reason, error.message);
    free(text);
    return read;
}

static void check_example(const char *name)
{
    static Graph graph, again;
    static char text[4000];
    ReadError error;
    char path[1000];
    snprintf(path, sizeof(path), EXAMPLES_DIR "/%s.txt", name);
    FILE *file = fopen(path, "rb");
    check(file != NULL, name);
    if (file != NULL) {
        text[fread(text, 1, sizeof(text) - 1, file)] = '\0';
        fclose(file);
        check(graph_read(&graph, text, 0, &error) && graph_output(&graph) != NO_NODE
                && write_and_read(&graph, &again)
                && same_picture(&graph, &again, false),
            "makes the same picture");
    }
}

// Every kind of node, with names that also mean something else in a file.
static void check_everything(void)
{
    static const char *const names[] = {"Width", "Above", "Place", "To", "Fire", "Palette", "Degrees", "Show",
        "End", "Flat", "Large hat 2", "Left of", "On", "Size", "Material", "Custom"};
    static Graph graph, again;
    graph = (Graph){0};
    // Backwards, so that the numbers are not the order.
    for (int kind = NODE_OUTPUT; kind >= 0; kind--) {
        const int index = graph_add(&graph, (NodeKind)kind);
        const NodeInfo *info = node_info((NodeKind)kind);
        graph_rename(&graph, index, names[kind]);
        // Every third node has no place.
        graph.nodes[index].placed = kind % 3 > 0;
        graph.nodes[index].x = kind % 3 > 0 ? kind * 100 - 500 : 0;
        graph.nodes[index].y = kind % 3 > 0 ? kind * -7 : 0;
        for (int i = 0; i < NODE_MAX_SETTINGS && info->settings[i].name != NULL; i++) {
            const double low = info->settings[i].min, high = info->settings[i].max;
            graph_set(&graph, index, i, info->settings[i].choices != NULL ? high : low + (high - low) / 3);
        }
    }
    for (int i = 0; i < graph.count - 1; i++) {
        for (int j = 0; j < node_info(graph.nodes[i].kind)->input_count && i + 1 + j < graph.count; j++) {
            graph_connect(&graph, i + 1 + j, i, j);
        }
    }
    bool same = write_and_read(&graph, &again);
    for (int i = 0; same && i < graph.count; i++) {
        int other = 0;
        while (other < again.count - 1 && strcmp(graph.nodes[i].name, again.nodes[other].name) != 0) {
            other++;
        }
        const Node *a = &graph.nodes[i], *b = &again.nodes[other];
        same = strcmp(a->name, b->name) == 0 && a->kind == b->kind && a->placed == b->placed && a->x == b->x
            && a->y == b->y;
        for (int j = 0; same && j < NODE_MAX_SETTINGS; j++) {
            const double change = a->settings[j] - b->settings[j];
            same = change < 1e-9 && change > -1e-9;
        }
        for (int j = 0; same && j < NODE_MAX_INPUTS; j++) {
            same = a->inputs[j] == NO_NODE ? b->inputs[j] == NO_NODE
                : b->inputs[j] != NO_NODE
                    && strcmp(graph.nodes[a->inputs[j]].name, again.nodes[b->inputs[j]].name) == 0;
        }
    }
    check(same, "every name, place, setting and line is the same");
}

// The first result needs a later node. It must still be behind the second one.
static void check_order(void)
{
    static Graph graph, again;
    graph = (Graph){0};
    const int move = graph_add(&graph, NODE_MOVE);
    graph_add(&graph, NODE_RECTANGLE);
    graph_connect(&graph, graph_add(&graph, NODE_ELLIPSE), move, 0);
    check(write_and_read(&graph, &again) && same_picture(&graph, &again, true), "what is in front stays there");
}

// Four balls, with gaps between them. The third is attached to the fourth, which comes later.
static void check_combine(void)
{
    static Graph graph, again;
    graph = (Graph){0};
    const int combine = graph_add(&graph, NODE_COMBINE), rows[] = {1, 2, 4, 6};
    for (int i = 0; i < 4; i++) {
        const int ball = graph_add(&graph, NODE_ELLIPSE);
        graph_set(&graph, ball, 0, 5 + i);
        graph_connect(&graph, ball, combine, rows[i]);
    }
    graph_attach(&graph, combine, 4, (Attachment){SIDE_LEFT, 6, 2.5});
    graph_attach(&graph, combine, 6, (Attachment){SIDE_BELOW, 1, 0});
    graph_attach(&graph, combine, 1, (Attachment){SIDE_MIDDLE, 2, -1});
    graph.nodes[combine].hidden_inputs[2] = true;
    graph.nodes[1].hidden = true;
    const int cut = graph_add(&graph, NODE_CUT);
    graph_connect(&graph, combine, cut, 1);
    graph_add(&graph, NODE_OUTPUT);

    bool same = write_and_read(&graph, &again);
    const Node *a = &graph.nodes[combine], *b = &again.nodes[4];
    for (int i = 0; same && i < NODE_MAX_INPUTS; i++) {
        const Attachment *left = &a->attached[i], *right = &b->attached[i];
        same = (a->inputs[i] == NO_NODE) == (b->inputs[i] == NO_NODE) && a->hidden_inputs[i] == b->hidden_inputs[i]
            && left->side == right->side && left->to == right->to && left->distance == right->distance;
    }
    check(same, "free dots, eyes and attached objects of Combine are the same");
    check(same && again.nodes[0].hidden && !again.nodes[1].hidden && !b->hidden, "so are the eyes of nodes");
    check(same && again.nodes[5].inputs[0] == NO_NODE && again.nodes[5].inputs[1] == 4
            && again.nodes[6].inputs[0] == NO_NODE,
        "and the free dots of others");

    // The first ball is gone, so what was attached to it is free.
    graph.nodes[combine].inputs[1] = NO_NODE;
    check(write_and_read(&graph, &again) && same_picture(&graph, &again, true), "without one of them too");
}

int main(void)
{
    check_example("axe");
    check_example("flower");
    check_example("hammer");
    check_example("snowman");
    check_everything();
    check_order();
    check_combine();

    static Graph graph;
    graph_group(&graph, (bool[GRAPH_MAX_NODES]){[0] = graph_add(&graph, NODE_ELLIPSE) == 0}, (char[160]){0}, 160);
    const char *reason;
    check(graph_write(&graph, &reason) == NULL && reason != NULL, "a box is refused");
    return failures == 0 ? 0 : 1;
}
