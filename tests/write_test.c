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
    ReadError error = {0};
    char *text = graph_write(graph, NULL);
    const bool read = text != NULL && graph_read(again, text, 0, &error) && again->count == graph->count;
    printf("%s%s\n", text != NULL ? text : "no text", error.message);
    free(text);
    return read;
}

static void check_example(const char *name)
{
    static Graph graph, again;
    static char text[8000];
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

// An axis from outside is a dot of the box, also without its line. One that was never there isn't.
static void check_axis(void)
{
    static const char *const lines[] = {"m x", "m"};
    for (int i = 0; i < 2; i++) {
        static Graph graph, again;
        char text[200];
        ReadError error = {0};
        int node = 0, input = 0;
        snprintf(text, sizeof(text), "r = Rectangle\nx = Axis degrees 30\nb = Group\n  m = Move r\n"
            "  n = Mirror %s\nend\no = Output b", lines[i]);
        bool same = graph_read(&graph, text, 0, &error) && write_and_read(&graph, &again)
            && graph_group_dot(&again, 2, 1, &node, &input) == (i == 0);
        if (same && i == 0) {
            same = graph_set_line(&graph, NO_NODE, node, input) && write_and_read(&graph, &again)
                && graph_group_dot(&again, 2, 1, &node, &input) && again.nodes[node].kind == NODE_MIRROR;
        }
        check(same, "the axis of a box is the same");
    }
}

// Every kind of node, with names that also mean something else in a file.
static void check_everything(void)
{
    static const char *const names[] = {"Width", "Above", "Place", "To", "Fire", "Palette", "Degrees", "Show",
        "End", "Flat", "Large hat 2", "Left of", "On", "Size", "Material", "Custom", "Both ways", "Top", "Axis 2",
        "3D", "Changes", "Amount", "Bumps", "Seed", "Frame", "Tile", "Box", "Text", "Row", "Points", "Time"};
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
            // There is only the empty painting. The others have their own test.
            const double middle = info->settings[i].painting ? 0 : low + (high - low) / 3;
            graph_set(&graph, index, i, info->settings[i].choices != NULL ? high : middle);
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

    graph = (Graph){0};
    bool chosen[GRAPH_MAX_NODES] = {[0] = true};
    char reason[160];
    graph_add(&graph, NODE_ELLIPSE);
    graph_set(&graph, graph_add(&graph, NODE_RECTANGLE), 0, 5);
    graph_group(&graph, chosen, reason, sizeof(reason));
    check(write_and_read(&graph, &again) && same_picture(&graph, &again, true), "also behind a box");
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
    graph_attach(&graph, combine, 4, (Attachment){SIDE_LEFT, 6, 2.5, -4});
    graph_attach(&graph, combine, 6, (Attachment){SIDE_BELOW, 1, 0, 3});
    graph_attach(&graph, combine, 1, (Attachment){SIDE_MIDDLE, 2, -1});
    graph.nodes[combine].hidden_inputs[2] = true;
    graph.nodes[1].hidden = true;
    const int cut = graph_add(&graph, NODE_CUT);
    graph_connect(&graph, combine, cut, 1);
    graph_add(&graph, NODE_OUTPUT);

    bool same = write_and_read(&graph, &again);
    const Node *a = &graph.nodes[combine], *b = &again.nodes[combine];
    for (int i = 0; same && i < NODE_MAX_INPUTS; i++) {
        const Attachment *left = &a->attached[i], *right = &b->attached[i];
        same = (a->inputs[i] == NO_NODE) == (b->inputs[i] == NO_NODE) && a->hidden_inputs[i] == b->hidden_inputs[i]
            && left->side == right->side && left->to == right->to && left->distance == right->distance
            && left->shift == right->shift;
    }
    check(same, "free dots, eyes and attached objects of Combine are the same");
    check(same && again.nodes[1].hidden && !again.nodes[2].hidden && !b->hidden, "so are the eyes of nodes");
    check(same && again.nodes[5].inputs[0] == NO_NODE && again.nodes[5].inputs[1] == combine
            && again.nodes[6].inputs[0] == NO_NODE,
        "and the free dots of others");

    // The first ball is gone, so what was attached to it is free.
    graph.nodes[combine].inputs[1] = NO_NODE;
    check(write_and_read(&graph, &again) && same_picture(&graph, &again, true), "without one of them too");
}

// Tells whether two nodes have the same name, and so have all groups around them.
static bool same_path(const Graph *a, int i, const Graph *b, int j)
{
    while (i != NO_NODE && j != NO_NODE && strcmp(a->nodes[i].name, b->nodes[j].name) == 0) {
        i = a->nodes[i].group;
        j = b->nodes[j].group;
    }
    return i == NO_NODE && j == NO_NODE;
}

static bool same_node(const Graph *a, int i, const Graph *b, int j)
{
    const Node *left = &a->nodes[i], *right = &b->nodes[j];
    bool same = left->kind == right->kind && left->hidden == right->hidden && left->x == right->x
        && left->placed == right->placed && same_path(a, graph_result(a, i), b, graph_result(b, j));
    for (int k = 0; same && k < NODE_MAX_SETTINGS; k++) {
        same = left->settings[k] == right->settings[k] && left->shown[k] == right->shown[k];
    }
    for (int k = 0; same && k < NODE_MAX_INPUTS; k++) {
        const Attachment *here = &left->attached[k], *there = &right->attached[k];
        // A line from outside makes a dot, even if it only came there because a node between was deleted.
        const bool outside = left->group != NO_NODE && left->inputs[k] != NO_NODE
            && graph_box(a, left->inputs[k], left->group) == NO_NODE;
        same = same_path(a, left->inputs[k], b, right->inputs[k]) && left->hidden_inputs[k] == right->hidden_inputs[k]
            && here->side == there->side && here->to == there->to && here->distance == there->distance
            && here->shift == there->shift
            && (left->kind != NODE_COMBINE || (left->open[k] || outside) == right->open[k]);
    }
    return same;
}

static bool same_graph(const Graph *a, const Graph *b)
{
    int found = 0;
    for (int i = 0; i < a->count * b->count; i++) {
        if (same_path(a, i / b->count, b, i % b->count)) {
            if (!same_node(a, i / b->count, b, i % b->count)) {
                return false;
            }
            found++;
        }
    }
    return found == a->count && a->count == b->count;
}

// Does what a user could do, in any order. The names are few, so that many boxes have the same ones inside.
static void change_randomly(Graph *graph)
{
    static const char *const names[] = {"Blade", "End", "Hide", "Result", "Width", "Big one"};
    char reason[160];
    const int action = rand() % 13, a = graph->count > 0 ? rand() % graph->count : 0;
    const int b = graph->count > 0 ? rand() % graph->count : 0, row = rand() % 4;
    Node *node = &graph->nodes[a];
    if (graph->count < 4 || action < 2) {
        const int index = graph_add(graph, (NodeKind[]){NODE_ELLIPSE, NODE_COMBINE, NODE_CUT, NODE_TAPER}[row]);
        graph_put(graph, index, graph->count > 4 && node->kind == NODE_GROUP ? a : NO_NODE, names[rand() % 6]);
    } else if (action < 6) {
        // Only from a node that someone can see from there.
        const int from = graph_result(graph, b);
        const int visible = from != NO_NODE ? graph_box(graph, from, node->group) : NO_NODE;
        if (visible != NO_NODE && graph_result(graph, visible) == from) {
            graph_set_line(graph, from, a, row);
        } else {
            graph_set_line(graph, NO_NODE, a, row);
        }
    } else if (action == 6) {
        graph_attach(graph, a, row, (Attachment){(Side)(1 + rand() % 5), rand() % 4, rand() % 5 - 2, rand() % 3});
    } else if (action == 7) {
        node->hidden = node->kind != NODE_GROUP && !node->hidden;
        node->placed = true;
        node->x = rand() % 100;
        node->hidden_inputs[row] = node->kind == NODE_COMBINE && node->inputs[row] != NO_NODE;
    } else if (action == 8 && node->group != NO_NODE && graph_result(graph, a) != NO_NODE) {
        graph_use_result(graph, a, reason, sizeof(reason));
        node->shown[0] = node->kind == NODE_ELLIPSE;
    } else if (action == 9 && rand() % 3 == 0) {
        graph_remove(graph, a);
    } else if (action == 12) {
        graph_rename(graph, a, names[rand() % 6]);
    } else if (action > 9) {
        bool chosen[GRAPH_MAX_NODES] = {false};
        for (int i = 0; i < 3; i++) {
            const int next = rand() % graph->count;
            chosen[next] = graph->nodes[next].group == node->group;
        }
        chosen[a] = true;
        graph_group(graph, chosen, reason, sizeof(reason));
    }
}

// Takes away what a file can't have and what makes no difference, such as an attached object that is gone.
static void clean(Graph *graph)
{
    for (int i = 0; i < graph->count * NODE_MAX_INPUTS; i++) {
        Node *node = &graph->nodes[i / NODE_MAX_INPUTS];
        Attachment *attached = &node->attached[i % NODE_MAX_INPUTS];
        const bool there = node->inputs[i % NODE_MAX_INPUTS] != NO_NODE;
        if (!there || node->inputs[attached->to] == NO_NODE || attached->side == SIDE_NONE) {
            *attached = (Attachment){0};
        }
        node->hidden_inputs[i % NODE_MAX_INPUTS] = there && node->hidden_inputs[i % NODE_MAX_INPUTS];
        node->shown[0] = node->shown[0] && node->group != NO_NODE;
    }
}

static void check_random(void)
{
    static Graph graph, again;
    int wrong = 0, late = 0;
    for (int seed = 0; seed < 3000; seed++) {
        srand((unsigned)seed);
        graph = (Graph){0};
        for (int i = 0; i < 60; i++) {
            change_randomly(&graph);
        }
        clean(&graph);
        ReadError error = {0};
        char *text = graph_write(&graph, NULL);
        const bool same = text != NULL && graph_read(&again, text, 0, &error) && same_graph(&graph, &again);
        late += text != NULL && strstr(text, "\nconnect") != NULL;
        if (!same && wrong++ == 0) {
            printf("%s\nseed %d, line %d: %s\n", text != NULL ? text : "no text", seed, error.line, error.message);
        }
        free(text);
    }
    printf("%d of 3000 are wrong, %d have late lines\n", wrong, late);
    check(wrong == 0 && late > 0, "boxes made in any way are the same");
}

static bool same_links(const Graph *a, const Graph *from, const Graph *b, const Graph *again)
{
    bool same = same_graph(a, b);
    for (int i = 0; same && i < a->count * b->count; i++) {
        const Node *left = &a->nodes[i / b->count], *right = &b->nodes[i % b->count];
        if (same_path(a, i / b->count, b, i % b->count)) {
            same = same_path(from, left->original, again, right->original)
                && (left->original == NO_NODE || memcmp(left->own, right->own, sizeof(left->own)) == 0);
        }
    }
    return same;
}

// Makes an original of every box, as the editor does it, and boxes from random originals.
static void check_originals(void)
{
    static Graph graph, originals, again, originals_again;
    int wrong = 0, copied = 0;
    for (int seed = 0; seed < 1000; seed++) {
        srand((unsigned)seed);
        graph = originals = (Graph){0};
        for (int i = 0; i < 30; i++) {
            change_randomly(&graph);
        }
        for (int i = 0; i < 8; i++) {
            const bool back = i % 2 == 1 && originals.count > 0;
            Graph *from = back ? &originals : &graph, *to = back ? &graph : &originals;
            const int box = rand() % (from->count + 1), first = to->count;
            if (box == from->count || from->nodes[box].kind != NODE_GROUP) {
                continue;
            }
            bool marked[GRAPH_MAX_NODES] = {[0] = false};
            marked[box] = true;
            graph_put(to, graph_copy(to, from, box, back), NO_NODE, from->nodes[box].name);
            for (int j = 0, next = first; j < from->count && next < to->count; j++) {
                if (graph_is_marked(from, j, marked)) {
                    Node *node = &graph.nodes[back ? next : j];
                    node->original = back ? j : next;
                    memset(node->own, 0, sizeof(node->own));
                    // Only settings that this kind has.
                    node->own[0] = node->kind == NODE_ELLIPSE && rand() % 2 == 0;
                    node->own[NODE_MAX_SETTINGS] = node->kind != NODE_GROUP && rand() % 3 == 0;
                    next++;
                }
            }
        }
        clean(&graph);
        clean(&originals);
        for (int i = 0; i < originals.count; i++) {
            copied += originals.nodes[i].original != NO_NODE;
        }
        ReadError error = {0};
        char *text = graph_write(&graph, &originals);
        const bool same = text != NULL && graph_read_all(&again, &originals_again, text, 0, &error)
            && same_links(&graph, &originals, &again, &originals_again)
            && same_links(&originals, &originals, &originals_again, &originals_again);
        if (!same && wrong++ == 0) {
            printf("%s\nseed %d, line %d: %s\n", text != NULL ? text : "no text", seed, error.line, error.message);
        }
        free(text);
    }
    printf("%d of 1000 are wrong, %d originals are copies\n", wrong, copied);
    check(wrong == 0 && copied > 0, "originals and their copies still know each other");

    // The result of the first one comes last now.
    ReadError error;
    char reason[160];
    graph_read(&originals, "a = Group\nb = Ellipse\nend\nc = Group\nd = Ellipse\nend", 0, &error);
    const int last = graph_add(&originals, NODE_CUT);
    graph_put(&originals, last, 0, "Last");
    graph_use_result(&originals, last, reason, sizeof(reason));
    char *text = graph_write(&graph, &originals);
    check(text != NULL && graph_read_all(&again, &originals_again, text, 0, &error)
            && strcmp(originals_again.nodes[0].name, "A") == 0,
        "the menu keeps its order");
    free(text);
}

// A group remembers the name of the file that it came from.
static void check_file(void)
{
    static Graph graph, again;
    ReadError error;
    check(graph_read(&graph, "g = Group\n  a = Rectangle\nend\n"
                             "write g \"my \\\"old\\\" tree.txt\"\no = Output g\n", 0, &error)
            && write_and_read(&graph, &again) && again.nodes[0].kind == NODE_GROUP
            && strcmp(again.nodes[0].text, "my \"old\" tree.txt") == 0,
        "a group keeps its file");
    check(!graph_read(&graph, "a = Rectangle\nwrite a \"tree.txt\"\n", 0, &error) && error.line == 2,
        "a shape has no file");
}

// Another box takes the place of one between two nodes, and then the old one is removed.
static void check_place(void)
{
    static Graph graph;
    ReadError error;
    check(graph_read(&graph, "a = Group\n  r = Rectangle\n  hide r\nend\nb = Group\n  e = Ellipse\nend\n"
                             "m = Move a\nc = Combine b a\no = Output c\n", 0, &error), "two boxes can be read");
    graph_take_place(&graph, 0, 2);
    check(graph.nodes[4].inputs[0] == 3 && graph.nodes[5].inputs[0] == 3 && graph.nodes[5].inputs[1] == 3,
        "all lines come from the other box");
    check(graph.nodes[3].hidden && graph.nodes[1].group == 0 && graph_result(&graph, 0) == 1,
        "it has the eye, and the old box still has its contents");
}

int main(void)
{
    check_example("axe");
    check_example("dragon");
    check_example("flag");
    check_example("island");
    check_example("sunset");
    check_example("sunflower");
    check_example("bricks");
    check_example("hills");
    check_example("meadow");
    check_example("flower");
    check_example("hammer");
    check_example("snowman");
    check_example("button");
    check_example("font");
    check_example("ghost");
    check_example("title");
    check_example("tree");
    check_example("oak");
    check_example("daisy");
    check_example("walk");
    check_example("sword");
    check_axis();
    check_everything();
    check_order();
    check_combine();

    check_random();
    check_originals();
    check_file();
    check_place();
    return failures == 0 ? 0 : 1;
}
