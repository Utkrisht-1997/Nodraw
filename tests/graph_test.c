// SPDX-License-Identifier: GPL-3.0-or-later
#include "graph.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static void print_graph(const Graph *graph)
{
    for (int i = 0; i < graph->count; i++) {
        const NodeInfo *info = node_info(graph->nodes[i].kind);
        printf("%2d %-9s", i, info->name);
        for (int j = 0; j < info->input_count; j++) {
            const int from = graph->nodes[i].inputs[j];
            printf("%s %s", j == 0 ? " <-" : ",", from == NO_NODE ? "(empty)" : node_info(graph->nodes[from].kind)->name);
        }
        printf("\n");
    }
}

static void check_connections(void)
{
    Graph graph = {0};
    const int blade = graph_add(&graph, NODE_BLADE);
    const int guard = graph_add(&graph, NODE_GUARD);
    const int handle = graph_add(&graph, NODE_HANDLE);
    const int pommel = graph_add(&graph, NODE_POMMEL);
    const int assemble = graph_add(&graph, NODE_ASSEMBLE);
    const int rotate = graph_add(&graph, NODE_ROTATE);
    const int shade = graph_add(&graph, NODE_SHADE);
    const int palette = graph_add(&graph, NODE_PALETTE);
    const int color = graph_add(&graph, NODE_COLOR);
    const int outline = graph_add(&graph, NODE_OUTLINE);

    const bool connected = graph_connect(&graph, blade, assemble, 0)
        && graph_connect(&graph, guard, assemble, 1)
        && graph_connect(&graph, handle, assemble, 2)
        && graph_connect(&graph, pommel, assemble, 3)
        && graph_connect(&graph, assemble, rotate, 0)
        && graph_connect(&graph, rotate, shade, 0)
        && graph_connect(&graph, shade, color, 0)
        && graph_connect(&graph, palette, color, 1)
        && graph_connect(&graph, color, outline, 0);
    check(connected, "the sword graph can be connected");
    check(graph.nodes[color].inputs[0] == shade && graph.nodes[color].inputs[1] == palette,
        "each connection goes to the right input");
    print_graph(&graph);

    check(!graph_connect(&graph, palette, rotate, 0), "a palette can't be rotated");
    check(graph.nodes[rotate].inputs[0] == assemble, "a refused connection changes nothing");
    check(!graph_connect(&graph, blade, rotate, 1), "an input that doesn't exist is refused");
    check(!graph_connect(&graph, color, assemble, -1), "a negative input is refused");
    check(!graph_connect(&graph, 99, assemble, 0), "a node that doesn't exist is refused");
    check(!graph_connect(&graph, blade, NO_NODE, 0), "connecting to no node is refused");

    const int dagger = graph_add(&graph, NODE_BLADE);
    graph_connect(&graph, dagger, assemble, 0);
    check(graph.nodes[assemble].inputs[0] == dagger, "a new connection replaces the old one");
}

static bool is_valid_order(const Graph *graph, const int order[GRAPH_MAX_NODES])
{
    bool done[GRAPH_MAX_NODES] = {false};
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[order[i]];
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            if (node->inputs[j] != NO_NODE && !done[node->inputs[j]]) {
                return false;
            }
        }
        if (done[order[i]]) {
            return false;
        }
        done[order[i]] = true;
    }
    return true;
}

// The nodes are added back to front, so their numbers are not the order.
static void check_order(void)
{
    Graph graph = {0};
    const int outline = graph_add(&graph, NODE_OUTLINE);
    const int color = graph_add(&graph, NODE_COLOR);
    const int palette = graph_add(&graph, NODE_PALETTE);
    const int shade = graph_add(&graph, NODE_SHADE);
    const int second = graph_add(&graph, NODE_ROTATE);
    const int first = graph_add(&graph, NODE_ROTATE);
    const int blade = graph_add(&graph, NODE_BLADE);
    const int assemble = graph_add(&graph, NODE_ASSEMBLE);
    const int guard = graph_add(&graph, NODE_GUARD);
    const bool connected = graph_connect(&graph, color, outline, 0)
        && graph_connect(&graph, shade, color, 0)
        && graph_connect(&graph, palette, color, 1)
        && graph_connect(&graph, second, shade, 0)
        && graph_connect(&graph, first, second, 0)
        && graph_connect(&graph, assemble, first, 0)
        && graph_connect(&graph, guard, assemble, 1);
    check(connected, "nodes can be connected in any order");
    check(graph_connect(&graph, blade, assemble, 0) && graph_connect(&graph, blade, assemble, 2),
        "one node can feed two inputs");

    int order[GRAPH_MAX_NODES] = {0};
    check(graph_order(&graph, order), "a graph without loops has an order");
    check(is_valid_order(&graph, order), "every node comes once, after the nodes it needs");
    printf("Order:");
    for (int i = 0; i < graph.count; i++) {
        printf(" %s", node_info(graph.nodes[order[i]].kind)->name);
    }
    printf("\n");

    check(!graph_connect(&graph, first, first, 0), "a node can't feed itself");
    check(!graph_connect(&graph, second, first, 0), "a loop of two nodes is refused");
    check(graph.nodes[first].inputs[0] == assemble, "a refused loop keeps the old connection");

    graph.nodes[first].inputs[0] = second;
    check(!graph_order(&graph, order), "a graph with a loop has no order");
}

static void check_settings(void)
{
    bool all_fit = true;
    for (int kind = 0; kind < NODE_KIND_COUNT; kind++) {
        const NodeInfo *info = node_info((NodeKind)kind);
        for (int i = 0; i < NODE_MAX_SETTINGS && info->settings[i].name != NULL; i++) {
            const SettingInfo *setting = &info->settings[i];
            printf("%-9s %-10s starts at %g, from %g to %g\n", info->name, setting->name, setting->start,
                setting->min, setting->max);
            all_fit = all_fit && setting->start >= setting->min && setting->start <= setting->max;
        }
    }
    check(all_fit, "every setting starts within its limits");

    Graph graph = {0};
    const int first = graph_add(&graph, NODE_GUARD);
    const int second = graph_add(&graph, NODE_GUARD);
    const double *settings = graph.nodes[second].settings;
    check(settings[0] == 11 && settings[1] == 2, "a new guard is 11 wide and 2 thick");
    check(graph_set(&graph, second, 1, 3) && settings[1] == 3, "a setting can be changed");
    check(settings[0] == 11 && graph.nodes[first].settings[1] == 2, "nothing else changes");

    check(graph_set(&graph, second, 1, 1) && graph_set(&graph, second, 1, 64), "both limits are allowed");
    check(!graph_set(&graph, second, 1, 0.9) && !graph_set(&graph, second, 1, 64.1), "values past them are not");
    check(!graph_set(&graph, second, 1, NAN), "a value that isn't a number is refused");
    check(settings[1] == 64, "a refused value changes nothing");
    check(!graph_set(&graph, second, 2, 0), "a setting without a name is refused");
    check(!graph_set(&graph, second, -1, 0) && !graph_set(&graph, second, NODE_MAX_SETTINGS, 0),
        "a setting that doesn't exist is refused");
    check(!graph_set(&graph, NO_NODE, 0, 11) && !graph_set(&graph, 2, 0, 11), "so is a node that doesn't exist");
}

static void check_reason(const Graph *graph, int from, int to, int input, const char *expected)
{
    char reason[160] = "old text";
    const bool possible = graph_can_connect(graph, from, to, input, reason, sizeof(reason));
    printf("\"%s\" ", reason);
    check(!possible && strcmp(reason, expected) == 0, "is the reason");
}

static void check_reasons(void)
{
    Graph graph = {0};
    const int guard = graph_add(&graph, NODE_GUARD), color = graph_add(&graph, NODE_COLOR);
    const int first = graph_add(&graph, NODE_ROTATE), second = graph_add(&graph, NODE_ROTATE);
    char reason[160] = "old text";
    check(graph_can_connect(&graph, first, second, 0, reason, sizeof(reason)) && reason[0] == '\0',
        "a possible connection needs no reason");
    check(graph.nodes[second].inputs[0] == NO_NODE, "asking connects nothing");

    graph_connect(&graph, first, second, 0);
    check_reason(&graph, guard, color, 1, "Old colorize needs a palette here, but Guard makes a part.");
    check_reason(&graph, first, first, 0, "Rotate can't use its own result.");
    check_reason(&graph, second, first, 0,
        "This would make a loop, because that Rotate already uses the result of this Rotate.");
    check_reason(&graph, NO_NODE, first, 0, "");
    check_reason(&graph, guard, guard, 0, "");
}

static void check_output(void)
{
    Graph graph = {0};
    check(graph_output(&graph) == NO_NODE, "an empty graph has no output");
    const int color = graph_add(&graph, NODE_COLOR);
    const int output = graph_output(&graph);
    check(output == 1 && graph.nodes[output].kind == NODE_OUTPUT, "an output is added");
    check(graph.nodes[output].inputs[0] == color, "it shows the last node");

    graph_add(&graph, NODE_BLADE);
    check(graph_output(&graph) == output && graph.count == 3, "later nodes don't add another one");
    graph.nodes[output].inputs[0] = NO_NODE;
    check(graph_output(&graph) == output && graph.nodes[output].inputs[0] == NO_NODE, "it can stay unconnected");

    graph = (Graph){0};
    graph_add(&graph, NODE_PALETTE);
    check(graph_output(&graph) == NO_NODE && graph.count == 1, "a palette is nothing to show");
    while (graph_add(&graph, NODE_COLOR) != NO_NODE) {
    }
    check(graph_output(&graph) == GRAPH_MAX_NODES - 1, "a full graph shows its last node");
}

static void check_move_input(void)
{
    Graph graph = {0};
    const int combine = graph_add(&graph, NODE_COMBINE);
    for (int i = 0; i < 4; i++) {
        graph_connect(&graph, graph_add(&graph, NODE_BLADE), combine, i);
    }
    const int *inputs = graph.nodes[combine].inputs;
    bool moved = graph_move_input(&graph, combine, 0, 2);
    moved = moved && inputs[0] == 2 && inputs[1] == 3 && inputs[2] == 1 && inputs[3] == 4;
    check(moved, "a connection moves down, and the others make room");
    moved = graph_move_input(&graph, combine, 3, 1) && graph_move_input(&graph, combine, 2, 2);
    moved = moved && inputs[0] == 2 && inputs[1] == 4 && inputs[2] == 3 && inputs[3] == 1;
    check(moved, "a connection moves up too");
    check(!graph_move_input(&graph, combine, 0, NODE_MAX_INPUTS) && !graph_move_input(&graph, combine, -1, 0)
            && !graph_move_input(&graph, 1, 0, 0) && !graph_move_input(&graph, 99, 0, 1),
        "an input that doesn't exist can't be moved");
}

static void check_attach(void)
{
    Graph graph = {0};
    const int combine = graph_add(&graph, NODE_COMBINE), blade = graph_add(&graph, NODE_BLADE);
    for (int i = 0; i < 3; i++) {
        graph_connect(&graph, blade, combine, i);
    }
    const Attachment *attached = graph.nodes[combine].attached;
    check(graph_attach(&graph, combine, 1, (Attachment){SIDE_ABOVE, 0, 2}) && attached[1].distance == 2
            && graph_attach(&graph, combine, 2, (Attachment){SIDE_LEFT, 1, 0}),
        "an object can be attached to an attached one");
    check(!graph_attach(&graph, combine, 0, (Attachment){SIDE_BELOW, 2, 0})
            && !graph_attach(&graph, combine, 0, (Attachment){SIDE_BELOW, 0, 0}) && attached[0].side == SIDE_NONE,
        "an object can't be attached to itself, not even through others");
    check(!graph_attach(&graph, combine, 0, (Attachment){SIDE_BELOW, 3, 0})
            && !graph_attach(&graph, blade, 0, (Attachment){SIDE_BELOW, 1, 0}),
        "both objects must be there");
    check(graph_attach(&graph, combine, 1, (Attachment){0}) && attached[1].side == SIDE_NONE
            && graph_attach(&graph, combine, 0, (Attachment){SIDE_BELOW, 2, 0}),
        "a free object can be attached again the other way round");
}

static void check_names(void)
{
    Graph graph = {0};
    for (int i = 0; i < 3; i++) {
        graph_add(&graph, NODE_BLADE);
    }
    const Node *nodes = graph.nodes;
    check(strcmp(nodes[0].name, "Blade") == 0 && strcmp(nodes[2].name, "Blade 3") == 0, "every node has its own name");
    check(graph_rename(&graph, 0, "Small hat") && graph_rename(&graph, 0, nodes[0].name)
            && strcmp(nodes[graph_add(&graph, NODE_BLADE)].name, "Blade") == 0,
        "a node can be renamed, and its old name is free again");
    static const char *const wrong[] = {"", "small HAT", "Small_hat", "2 hats", " hat", "hat ", "hat=2", "h\xC3\xBCt",
        "a name with more than thirty one"};
    bool refused = true;
    for (int i = 0; i < 9; i++) {
        refused = refused && !graph_rename(&graph, 1, wrong[i]) && strcmp(nodes[1].name, "Blade 2") == 0;
    }
    check(refused, "taken names and those that a file can't have are refused");
}

static void check_remove(void)
{
    Graph graph = {0};
    const int blade = graph_add(&graph, NODE_BLADE), assemble = graph_add(&graph, NODE_ASSEMBLE);
    const int shade = graph_add(&graph, NODE_SHADE);
    int color = graph_add(&graph, NODE_COLOR);
    const int palette = graph_add(&graph, NODE_PALETTE);
    graph_connect(&graph, blade, assemble, 0);
    graph_connect(&graph, assemble, shade, 0);
    graph_connect(&graph, shade, color, 0);
    graph_connect(&graph, palette, color, 1);

    graph_remove(&graph, shade);
    color--;
    check(graph.count == 4 && graph.nodes[color].kind == NODE_COLOR, "later nodes move down");
    check(graph.nodes[color].inputs[0] == assemble, "the two ends are joined");
    check(graph.nodes[color].inputs[1] == palette - 1, "other connections stay");

    graph_remove(&graph, assemble);
    color--;
    check(graph.nodes[color].inputs[0] == blade, "a single part takes the place of the sword");
    graph_remove(&graph, blade);
    graph_remove(&graph, NO_NODE);
    graph_remove(&graph, graph.count);
    check(graph.count == 2 && graph.nodes[0].inputs[1] == 1, "only nodes that exist can be removed");
}

int main(void)
{
    check_connections();
    check_order();
    check_settings();
    check_reasons();
    check_output();
    check_move_input();
    check_attach();
    check_names();
    check_remove();

    const char *types[] = {"part", "object", "shaded object", "palette", "image"};
    bool all_named = true;
    for (int kind = 0; kind < NODE_KIND_COUNT; kind++) {
        const NodeInfo *info = node_info((NodeKind)kind);
        all_named = all_named && info->name != NULL;
        printf("%-9s gives: %-14s needs:", info->name != NULL ? info->name : "?", types[info->output]);
        for (int i = 0; i < info->input_count; i++) {
            printf("%s %s", i == 0 ? "" : ",", types[info->inputs[i]]);
        }
        printf("%s\n", info->input_count == 0 ? " nothing" : "");
    }
    check(all_named, "every kind of node is described");

    Graph graph = {0};
    const int blade = graph_add(&graph, NODE_BLADE);
    const int color = graph_add(&graph, NODE_COLOR);
    check(blade == 0 && color == 1, "nodes are numbered from 0");
    check(graph.nodes[color].kind == NODE_COLOR, "a node remembers its kind");
    check(graph.nodes[color].inputs[0] == NO_NODE, "a new node has nothing connected");

    while (graph.count < GRAPH_MAX_NODES) {
        graph_add(&graph, NODE_BLADE);
    }
    check(graph_add(&graph, NODE_BLADE) == NO_NODE, "a full graph refuses more nodes");
    return failures == 0 ? 0 : 1;
}
