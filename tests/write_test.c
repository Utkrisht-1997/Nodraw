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
    static const char *const names[] = {"Width", "Above", "Distance", "To", "Fire", "Palette", "Degrees", "Show",
        "End", "Flat", "Large hat 2", "Left of", "On", "Size", "Material", "Custom"};
    static Graph graph, again;
    graph = (Graph){0};
    // Backwards, so that the numbers are not the order.
    for (int kind = NODE_OUTPUT; kind >= 0; kind--) {
        const int index = graph_add(&graph, (NodeKind)kind);
        const NodeInfo *info = node_info((NodeKind)kind);
        graph_rename(&graph, index, names[kind]);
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
        same = strcmp(a->name, b->name) == 0 && a->kind == b->kind;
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
    check(same, "every name, setting and line is the same");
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

static void check_refused(const char *text, int hidden, const char *expected)
{
    static Graph graph;
    ReadError error;
    const char *reason = NULL;
    bool right = graph_read(&graph, text, 0, &error);
    if (hidden != NO_NODE) {
        graph.nodes[hidden].hidden = true;
    }
    char *written = graph_write(&graph, &reason);
    right = right && written == NULL && strcmp(reason, expected) == 0;
    free(written);
    check(right, expected);
}

int main(void)
{
    check_example("axe");
    check_example("flower");
    check_everything();
    check_order();
    check_refused("a = Ellipse\nb = Combine a a above a", NO_NODE, "Attached objects can't be saved yet.");
    check_refused("a = Group\nb = Ellipse\nend", NO_NODE, "Boxes made of other nodes can't be saved yet.");
    check_refused("a = Ellipse", 0, "Closed eyes can't be saved yet.");

    Graph graph = {0};
    const char *reason;
    const int combine = graph_add(&graph, NODE_COMBINE), ball = graph_add(&graph, NODE_ELLIPSE);
    graph_connect(&graph, ball, combine, 1);
    check(graph_write(&graph, &reason) == NULL, "nor a free dot between two objects");
    graph_move_input(&graph, combine, 1, 0);
    graph_connect(&graph, ball, combine, 1);
    graph.nodes[combine].hidden_inputs[1] = true;
    check(graph_write(&graph, &reason) == NULL, "nor an object of Combine with a closed eye");
    graph_add(&graph, NODE_MOVE);
    graph.nodes[combine].hidden_inputs[1] = false;
    check(graph_write(&graph, &reason) == NULL, "nor a node that needs an object");
    return failures == 0 ? 0 : 1;
}
