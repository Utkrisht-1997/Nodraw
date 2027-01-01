// SPDX-License-Identifier: GPL-3.0-or-later
#include "write.h"

#include "animation.h"
#include "painting.h"

#include <math.h>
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
    const bool first = text->length > 0 && text->start != NULL && strchr("\n ", text->start[text->length - 1]) != NULL;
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

typedef struct {
    Text text;
    const Graph *graph;
    bool originals; // The graph is that of the originals.
    bool written[GRAPH_MAX_NODES];                 // A group only is after its end.
    bool late[GRAPH_MAX_NODES][NODE_MAX_INPUTS]; // This line has to wait until all nodes are there.
    int *paintings; // Their numbers in the program. In the file, the first one is 1.
    int painting_count;
} Writer;

// Returns the number in the file.
static int find_painting(const Writer *writer, int number)
{
    int found = 0;
    for (int i = 0; i < writer->painting_count; i++) {
        found = writer->paintings[i] == number ? i + 1 : found;
    }
    return found;
}

// Adds a painting, unless it is empty or was there already. It has how many pixels there are of a color, that color,
// and so on, row after row. -1 means nothing.
static void add_painting(Writer *writer, int number)
{
    const Painting *painting = painting_get(number);
    if (painting->width == 0 || find_painting(writer, number) > 0) {
        return;
    }
    int *larger = realloc(writer->paintings, (size_t)(writer->painting_count + 1) * sizeof(int));
    if (larger == NULL) {
        return;
    }
    writer->paintings = larger;
    writer->paintings[writer->painting_count++] = number;
    Text *text = &writer->text;
    add(text, "%spainting %d %d %d %d", writer->painting_count == 1 ? "\n" : "", writer->painting_count, painting->left,
        painting->top, painting->width);
    const int size = painting->width * painting->height;
    for (int i = 0, same = 1; i < size; i++, same++) {
        const Color color = painting->pixels[i];
        if (i + 1 == size || memcmp(&color, &painting->pixels[i + 1], sizeof(color)) != 0) {
            add(text, " %d %d", same, color.a > 0 ? color.r * 65536 + color.g * 256 + color.b : -1);
            same = 0;
        }
    }
    add(text, "\n");
}

static void add_paintings(Writer *writer, const Graph *graph)
{
    for (int i = 0; graph != NULL && i < graph->count; i++) {
        const Node *node = &graph->nodes[i];
        for (int j = 0; j < NODE_MAX_SETTINGS; j++) {
            if (node_info(node->kind)->settings[j].painting) {
                add_painting(writer, (int)node->settings[j]);
            }
        }
        for (int j = 0; j < node->key_count; j++) {
            const int setting = node->keys[j].setting;
            if (setting < NODE_MAX_SETTINGS && node_info(node->kind)->settings[setting].painting) {
                add_painting(writer, (int)node->keys[j].value);
            }
        }
    }
}

// Starts a line in this group.
static void start_line(Writer *writer, int group, const char *word)
{
    if (writer->originals) {
        add(&writer->text, "  ");
    }
    for (int i = group; i != NO_NODE; i = writer->graph->nodes[i].group) {
        add(&writer->text, "  ");
    }
    add_word(&writer->text, word);
}

// Adds the name of a node as seen from this group: "tip", or "blade tip" if it is in a group in there.
static void add_path(Writer *writer, int group, int index)
{
    const Node *node = &writer->graph->nodes[index];
    if (node->group != group) {
        add_path(writer, group, node->group);
    }
    add_word(&writer->text, node->name);
}

// Returns the box that stands for this node in the group: the node itself, or a group with that result.
static int find_box(const Graph *graph, int index, int group)
{
    const int box = graph_box(graph, index, group);
    return box != NO_NODE && graph_result(graph, box) == index ? box : index;
}

// Tells whether graph_read would find this source by its name alone. Returns its box, or else NO_NODE.
static int find_source(const Writer *writer, int from, int index)
{
    const Graph *graph = writer->graph;
    const int own = graph->nodes[index].group;
    int group = own;
    while (graph_box(graph, from, group) == NO_NODE) {
        group = graph->nodes[group].group;
    }
    const int box = find_box(graph, from, group);
    if (!writer->written[box] || graph->nodes[box].group != group) {
        return NO_NODE;
    }
    // A node further inside with the same name would be found first.
    for (int inner = own; inner != group; inner = graph->nodes[inner].group) {
        for (int i = 0; i < graph->count; i++) {
            if (graph->nodes[i].group == inner && graph_is_same_name(graph->nodes[i].name, graph->nodes[box].name)) {
                return NO_NODE;
            }
        }
    }
    return box;
}

// Adds what belongs to the lines of a Combine: closed eyes and attached objects.
static void add_rows(Writer *writer, int group, int index)
{
    static const char *const sides[] = {"", "above", "below", "left_of", "right_of", "on"};
    const Node *node = &writer->graph->nodes[index];
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        if (node->hidden_inputs[i] && node->inputs[i] != NO_NODE) {
            start_line(writer, group, "hide");
            add_path(writer, group, index);
            add(&writer->text, " %d\n", i + 1);
        }
    }
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        const Attachment *attached = &node->attached[i];
        // If the other object is gone, this one isn't attached to anything right now.
        if (attached->side == SIDE_NONE || node->inputs[i] == NO_NODE || node->inputs[attached->to] == NO_NODE) {
            continue;
        }
        start_line(writer, group, "attach");
        add_path(writer, group, index);
        add(&writer->text, " %d %s %d", i + 1, sides[attached->side], attached->to + 1);
        if (attached->distance != 0) {
            add(&writer->text, " distance");
            add_number(&writer->text, attached->distance);
        }
        if (attached->shift != 0) {
            add(&writer->text, " shift");
            add_number(&writer->text, attached->shift);
        }
        add(&writer->text, "\n");
    }
}

// Adds the place and the eye, which every kind of node has.
static void add_box(Writer *writer, int index)
{
    const Node *node = &writer->graph->nodes[index];
    if (node->placed) {
        start_line(writer, node->group, "place");
        add_word(&writer->text, node->name);
        add(&writer->text, " %.0f %.0f\n", node->x, node->y);
    }
    if (node->hidden) {
        start_line(writer, node->group, "hide");
        add_word(&writer->text, node->name);
        add(&writer->text, "\n");
    }
}

static void add_shown(Writer *writer, int index)
{
    const Node *node = &writer->graph->nodes[index];
    const NodeInfo *info = node_info(node->kind);
    bool any = false;
    for (int i = 0; i < NODE_MAX_SETTINGS && node->group != NO_NODE; i++) {
        if (node->shown[i] && info->settings[i].name != NULL) {
            if (!any) {
                start_line(writer, node->group, "show");
                add_word(&writer->text, node->name);
            }
            add_word(&writer->text, info->settings[i].name);
            any = true;
        }
    }
    add(&writer->text, any ? "\n" : "");
}

// Adds a line such as "keys arm degrees 1 0 4 90 even" for every setting that has keys. People count frames from 1.
static void add_keys(Writer *writer, const Node *node)
{
    Text *text = &writer->text;
    for (int i = 0; i < node->key_count; i++) {
        const Key *key = &node->keys[i];
        if (i == 0 || key->setting != node->keys[i - 1].setting) {
            start_line(writer, node->group, "keys");
            add_word(text, node->name);
            if (key->setting >= KEY_POINT) {
                add(text, " point %d", key->setting - KEY_POINT + 1);
            } else {
                add_word(text, key->setting == OWN_EYE ? "eye" : node_info(node->kind)->settings[key->setting].name);
            }
        }
        add_number(text, key->frame + 1);
        // A float is only almost 0.1.
        const bool painting = key->setting < NODE_MAX_SETTINGS
            && node_info(node->kind)->settings[key->setting].painting;
        add_number(text, painting ? find_painting(writer, (int)key->value) : round(key->value * 10000.0) / 10000);
        if (key->setting >= KEY_POINT) {
            add_number(text, round(key->second * 10000.0) / 10000);
        }
        add(text, key->way == KEY_EVEN ? " even" : key->way == KEY_JUMP ? " jump" : "");
        if (i == node->key_count - 1 || node->keys[i + 1].setting != key->setting) {
            add(text, "\n");
        }
    }
}

// Adds a line such as "write title "Game over"".
static void add_text(Writer *writer, const Node *node)
{
    start_line(writer, node->group, "write");
    add_word(&writer->text, node->name);
    add(&writer->text, " \"");
    for (const char *letter = node->text; *letter != '\0'; letter++) {
        add(&writer->text, *letter == '"' || *letter == '\\' ? "\\%c" : "%c", *letter);
    }
    add(&writer->text, "\"\n");
}

static void add_node(Writer *writer, int index)
{
    Text *text = &writer->text;
    const Graph *graph = writer->graph;
    const Node *node = &graph->nodes[index];
    const NodeInfo *info = node_info(node->kind);
    start_line(writer, node->group, node->name);
    add(text, " =");
    add_word(text, info->name);
    int count = info->input_count;
    // Combine has as many dots as it needs, and an axis can be left out.
    while (count > 0 && node->inputs[count - 1] == NO_NODE
        && (node->kind == NODE_COMBINE || info->inputs[count - 1] == VALUE_AXIS)) {
        count--;
    }
    bool late = false;
    for (int i = 0; i < count; i++) {
        const int source = node->inputs[i] != NO_NODE ? find_source(writer, node->inputs[i], index) : NO_NODE;
        add_word(text, source != NO_NODE ? graph->nodes[source].name : "?");
        writer->late[index][i] = node->inputs[i] != NO_NODE && source == NO_NODE;
        late = late || writer->late[index][i];
    }
    // All of them, so that the picture stays the same if a start value changes one day.
    for (int i = 0; i < NODE_MAX_SETTINGS && info->settings[i].name != NULL; i++) {
        if (info->settings[i].text) {
            continue; // It gets its own line.
        }
        // So an older Nodraw can still open what doesn't use these.
        const bool newer = i == graph_shape_surface(node->kind)
            || (node->kind == NODE_MATERIAL && i >= MATERIAL_COLORS)
            || (node->kind == NODE_COLORIZE && i >= COLORIZE_COLORS + RAMP_DARKS);
        if (newer && node->settings[i] == info->settings[i].start) {
            continue;
        }
        add_word(text, info->settings[i].name);
        if (info->settings[i].choices != NULL) {
            add_word(text, info->settings[i].choices[(int)node->settings[i]]);
        } else if (info->settings[i].painting) {
            add(text, " %d", find_painting(writer, (int)node->settings[i]));
        } else {
            add_number(text, node->settings[i]);
        }
    }
    add(text, "\n");
    writer->written[index] = true;
    if (node->kind == NODE_CURVE) {
        start_line(writer, node->group, "points");
        add_word(text, node->name);
        for (int i = 0; i < node->point_count; i++) {
            add_number(text, node->points[i].place.x);
            add_number(text, node->points[i].place.y);
            add(text, node->points[i].corner ? " corner" : "");
        }
        add(text, "\n");
    }
    if (node->kind == NODE_TEXT) {
        add_text(writer, node);
    }
    for (int i = 0; i < NODE_MAX_SETTINGS; i++) {
        if (node->ranges[i].on) {
            start_line(writer, node->group, "vary");
            add_word(text, node->name);
            add_word(text, info->settings[i].name);
            add_number(text, round(node->ranges[i].from * 10000.0) / 10000);
            add_number(text, round(node->ranges[i].to * 10000.0) / 10000);
            add(text, "\n");
        }
    }
    add_keys(writer, node);
    add_box(writer, index);
    add_shown(writer, index);
    for (int i = 0; i < NODE_MAX_INPUTS && node->group != NO_NODE; i++) {
        if (node->open[i] && (node->kind == NODE_COMBINE || info->inputs[i] == VALUE_AXIS)) {
            start_line(writer, node->group, "open");
            add_word(text, node->name);
            add(text, " %d\n", i + 1);
        }
    }
    if (!late) {
        add_rows(writer, node->group, index);
    }
}

// Adds everything in this group. The order stays, because it decides about the dots and sliders of a box, and
// about what is in front.
static void add_contents(Writer *writer, int group)
{
    const Graph *graph = writer->graph;
    for (int i = 0; i < graph->count; i++) {
        const int box = graph_box(graph, i, group);
        const int result = box != NO_NODE ? graph_result(graph, box) : NO_NODE;
        // A group comes where its result is, because the nodes that need it are usually later. The originals
        // don't need each other, so they stay in the order of the menu.
        const bool at_result = result != NO_NODE && !(writer->originals && group == NO_NODE);
        if (box == NO_NODE || i != (at_result ? result : box)) {
            continue;
        }
        if (graph->nodes[box].kind != NODE_GROUP) {
            add_node(writer, box);
            continue;
        }
        start_line(writer, group, graph->nodes[box].name);
        add(&writer->text, " = Group\n");
        add_contents(writer, box);
        if (result != NO_NODE) {
            start_line(writer, box, "result");
            add_path(writer, box, find_box(graph, result, box));
            add(&writer->text, "\n");
        }
        start_line(writer, group, "end");
        add(&writer->text, "\n");
        writer->written[box] = true;
        if (graph->nodes[box].text[0] != '\0') {
            add_text(writer, &graph->nodes[box]);
        }
        add_box(writer, box);
    }
}

// Now every node is there, so the rest of the lines can follow.
static void add_late_lines(Writer *writer)
{
    for (int i = 0; i < writer->graph->count; i++) {
        bool late = false;
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            if (writer->late[i][j]) {
                start_line(writer, NO_NODE, "connect");
                add_path(writer, NO_NODE, i);
                add(&writer->text, " %d", j + 1);
                add_path(writer, NO_NODE, find_box(writer->graph, writer->graph->nodes[i].inputs[j], NO_NODE));
                add(&writer->text, "\n");
                late = true;
            }
        }
        if (late) {
            add_rows(writer, NO_NODE, i);
        }
    }
}

// Adds what every node was copied from, and what differs from that.
static void add_links(Writer *writer, const Graph *originals)
{
    for (int i = 0; i < writer->graph->count; i++) {
        const Node *node = &writer->graph->nodes[i];
        if (node->original == NO_NODE) {
            continue;
        }
        start_line(writer, NO_NODE, "from");
        add_path(writer, NO_NODE, i);
        add(&writer->text, " =");
        const Graph *graph = writer->graph;
        writer->graph = originals;
        add_path(writer, NO_NODE, node->original);
        writer->graph = graph;
        add(&writer->text, "\n");
        bool any = false;
        // A group has no settings, and its eye is that of its result.
        for (int j = 0; j < OWN_COUNT && node->kind != NODE_GROUP; j++) {
            if (node->own[j] && !any) {
                start_line(writer, NO_NODE, "own");
                add_path(writer, NO_NODE, i);
                any = true;
            }
            if (node->own[j]) {
                add_word(&writer->text, j == OWN_EYE ? "eye"
                    : j == OWN_POINTS      ? "points"
                                           : node_info(node->kind)->settings[j].name);
            }
        }
        add(&writer->text, any ? "\n" : "");
    }
}

char *graph_write(const Graph *shown, const Graph *originals)
{
    // A file always has the values of the first frame. Otherwise, looking at another one would be a change.
    Graph *graph = malloc(sizeof(Graph));
    if (graph == NULL) {
        return NULL;
    }
    memcpy(graph, shown, sizeof(Graph));
    animation_show(graph, animation_timing(graph), 0);
    Writer writer = {.text = {malloc(1000), 0, 1000}, .graph = graph};
    add(&writer.text, WRITE_FIRST_LINE);
    add_paintings(&writer, graph);
    add_paintings(&writer, originals);
    add_contents(&writer, NO_NODE);
    add_late_lines(&writer);
    for (int i = 0; i < graph->color_count; i++) {
        const char *const first = graph->only_offered ? "\n# Colors to choose from\ncolors %d"
            : "\n# The only colors of this picture\npalette %d";
        add(&writer.text, i == 0 ? first : " %d", graph->colors[i]);
    }
    add(&writer.text, graph->color_count > 0 ? "\n" : "");
    if (originals != NULL && originals->count > 0) {
        add(&writer.text, "\n# My nodes, and which boxes were made from them\noriginals\n");
        writer = (Writer){.text = writer.text, .graph = originals, .originals = true,
            .paintings = writer.paintings, .painting_count = writer.painting_count};
        add_contents(&writer, NO_NODE);
        add_late_lines(&writer);
        add_links(&writer, originals);
        add(&writer.text, "end\n");
        writer.graph = graph;
        writer.originals = false;
        add_links(&writer, originals);
    }
    free(graph);
    free(writer.paintings);
    return writer.text.start;
}
