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

static void add_eyes(Text *text, const Node *node)
{
    if (node->hidden) {
        add(text, "hide");
        add_word(text, node->name);
        add(text, "\n");
    }
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        if (node->hidden_inputs[i] && node->inputs[i] != NO_NODE) {
            add(text, "hide");
            add_word(text, node->name);
            add(text, " %d\n", i + 1);
        }
    }
}

static void add_attachment(Text *text, const Node *node, int input)
{
    static const char *const sides[] = {"", "above", "below", "left_of", "right_of", "on"};
    const Attachment *attached = &node->attached[input];
    // If the other object is gone, this one isn't attached to anything right now.
    if (attached->side == SIDE_NONE || node->inputs[input] == NO_NODE || node->inputs[attached->to] == NO_NODE) {
        return;
    }
    add(text, "attach");
    add_word(text, node->name);
    add(text, " %d %s %d", input + 1, sides[attached->side], attached->to + 1);
    if (attached->distance != 0) {
        add(text, " distance");
        add_number(text, attached->distance);
    }
    add(text, "\n");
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
    int count = info->input_count;
    // Combine has as many dots as it needs.
    while (node->kind == NODE_COMBINE && count > 0 && node->inputs[count - 1] == NO_NODE) {
        count--;
    }
    for (int i = 0; i < count; i++) {
        add_word(text, node->inputs[i] != NO_NODE ? graph->nodes[node->inputs[i]].name : "?");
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
    if (node->placed) {
        add(text, "place");
        add_word(text, node->name);
        add(text, " %.0f %.0f\n", node->x, node->y);
    }
    add_eyes(text, node);
    for (int i = 0; i < count; i++) {
        add_attachment(text, node, i);
    }
}

char *graph_write(const Graph *graph, const char **reason)
{
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].kind == NODE_GROUP) {
            *reason = "Boxes made of other nodes can't be saved yet.";
            return NULL;
        }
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
