// SPDX-License-Identifier: GPL-3.0-or-later
#include "write.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Grows while it is written. Start is NULL after memory ran out.
typedef struct {
    char *start;
    size_t length, size;
} Text;

// Works like printf, for up to 100 letters at a time.
static void add(Text *text, const char *format, ...)
{
    if (text->start != NULL && text->size - text->length < 100) {
        char *larger = realloc(text->start, text->size * 2);
        if (larger == NULL) {
            free(text->start);
        }
        text->start = larger;
        text->size *= 2;
    }
    if (text->start != NULL) {
        va_list values;
        va_start(values, format);
        text->length += (size_t)vsnprintf(text->start + text->length, 100, format, values);
        va_end(values);
    }
}

// A space would end the word, so it becomes a _.
static void add_word(Text *text, const char *word)
{
    const bool first = text->length > 0 && text->start != NULL && text->start[text->length - 1] == '\n';
    add(text, "%s%s", first ? "" : " ", word);
    for (size_t i = text->length - strlen(word); text->start != NULL && i < text->length; i++) {
        text->start[i] = text->start[i] == ' ' ? '_' : text->start[i];
    }
}

// Writes 0.1 and not 0.100000000.
static void add_number(Text *text, double value)
{
    char number[40];
    int length = snprintf(number, sizeof(number), "%.9f", value);
    while (number[length - 1] == '0') {
        length--;
    }
    length -= number[length - 1] == '.';
    add(text, " %.*s", length, number);
}

// Adds one line for this node, and before it one for every node it needs.
static void add_node(Text *text, const Graph *graph, int index, bool written[GRAPH_MAX_NODES])
{
    const Node *node = &graph->nodes[index];
    const NodeInfo *info = node_info(node->kind);
    if (written[index]) {
        return;
    }
    written[index] = true;
    // A line can only use nodes above it.
    for (int i = 0; i < info->input_count; i++) {
        if (node->inputs[i] != NO_NODE) {
            add_node(text, graph, node->inputs[i], written);
        }
    }
    add_word(text, node->name);
    add(text, " =");
    add_word(text, info->name);
    for (int i = 0; i < info->input_count; i++) {
        if (node->inputs[i] != NO_NODE) {
            add_word(text, graph->nodes[node->inputs[i]].name);
        }
    }
    // All of them, so that the picture stays the same if a start value changes one day.
    for (int i = 0; i < NODE_MAX_SETTINGS && info->settings[i].name != NULL; i++) {
        add_word(text, info->settings[i].name);
        if (info->settings[i].choices != NULL) {
            add_word(text, info->settings[i].choices[(int)node->settings[i]]);
        } else {
            add_number(text, node->settings[i]);
        }
    }
    add(text, "\n");
}

// Returns what a file can't hold yet, or NULL if there is nothing like that.
static const char *find_problem(const Graph *graph)
{
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[i];
        bool free_before = false;
        if (node->kind == NODE_GROUP) {
            return "Boxes made of other nodes can't be saved yet.";
        }
        if (node->hidden) {
            return "Closed eyes can't be saved yet.";
        }
        for (int j = 0; j < node_info(node->kind)->input_count; j++) {
            const bool connected = node->inputs[j] != NO_NODE;
            if (connected && node->attached[j].side != SIDE_NONE) {
                return "Attached objects can't be saved yet.";
            }
            if (connected && node->hidden_inputs[j]) {
                return "Closed eyes can't be saved yet.";
            }
            if (node->kind == NODE_COMBINE ? connected && free_before : !connected) {
                return "Nodes with a free dot can't be saved yet.";
            }
            free_before = free_before || !connected;
        }
    }
    return NULL;
}

char *graph_write(const Graph *graph, const char **reason)
{
    *reason = find_problem(graph);
    if (*reason != NULL) {
        return NULL;
    }
    Text text = {malloc(1000), 0, 1000};
    bool written[GRAPH_MAX_NODES] = {false};
    add(&text, "# A picture made with Nodraw\n");
    for (int i = 0; i < graph->count; i++) {
        add_node(&text, graph, i, written);
    }
    *reason = text.start == NULL ? "There is not enough memory." : NULL;
    return text.start;
}
