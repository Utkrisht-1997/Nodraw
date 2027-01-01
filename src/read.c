// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"

#include "animation.h"
#include "painting.h"
#include "seed.h"
#include "variation.h"
#include "token.h"

#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Works like printf. Always returns false, so that callers can return it.
static bool fail(ReadError *error, int line, const char *format, ...)
{
    error->line = line;
    va_list values;
    va_start(values, format);
    vsnprintf(error->message, sizeof(error->message), format, values);
    va_end(values);
    return false;
}

static char to_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

// Capitals don't matter, and a _ stands for a space.
static bool is_word(const Token *token, const char *name)
{
    for (int i = 0; i < token->length; i++) {
        const char expected = name[i] == ' ' ? '_' : to_lower(name[i]);
        if (to_lower(token->start[i]) != expected) {
            return false;
        }
    }
    return name[token->length] == '\0';
}

// Returns the first node of this group with this name, or NO_NODE.
static int find_inside(const Graph *graph, int group, const Token *word)
{
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].group == group && is_word(word, graph->nodes[i].name)) {
            return i;
        }
    }
    return NO_NODE;
}

// Looks for a node this one can use: first next to it, and then outside of its group, further and
// further. Of a group, it returns the node that makes its result.
static int find_node(const Graph *graph, int index, const Token *word)
{
    int own = index, group, found;
    do {
        group = graph->nodes[own].group;
        found = find_inside(graph, group, word);
        // Neither the node itself nor a group around it can be used.
        found = found == own ? NO_NODE : found;
        own = group;
    } while (found == NO_NODE && group != NO_NODE);
    return found == NO_NODE ? NO_NODE : graph_result(graph, found);
}

static int find_setting(const NodeInfo *info, const Token *word)
{
    for (int i = 0; i < NODE_MAX_SETTINGS && info->settings[i].name != NULL; i++) {
        if (is_word(word, info->settings[i].name)) {
            return i;
        }
    }
    // When there were only four shades, these were their names.
    const int first = graph_first_shade((NodeKind)(info - node_info((NodeKind)0)));
    return first < 0               ? -1
        : is_word(word, "Darkest")   ? first + RAMP_DARK_2
        : is_word(word, "Dark")      ? first + RAMP_DARK_1
        : is_word(word, "Brightest") ? first + RAMP_LIGHT_1
                                     : -1;
}

// The numbers in the program of all paintings in this file, which always come before what uses them.
static struct {
    int *numbers;
    int count;
} paintings;

// Returns -1 if there is no such painting. 0 is an empty one.
static int find_painting(double number)
{
    const bool found = number >= 1 && number <= paintings.count;
    return number == 0 ? 0 : found ? paintings.numbers[(int)number - 1] : -1;
}

// Returns the number of the choice with this name, or -1 if the setting has none.
static int find_choice(const NodeInfo *info, const Token *setting, const Token *word)
{
    const int index = find_setting(info, setting);
    const char *const *choices = index >= 0 ? info->settings[index].choices : NULL;
    for (int i = 0; choices != NULL && choices[i] != NULL; i++) {
        // "Keep surface" was called "Same surface" in older files.
        char old[32] = "Same";
        const bool renamed = strncmp(choices[i], "Keep ", 5) == 0;
        snprintf(old + 4, sizeof(old) - 4, "%s", choices[i] + (renamed ? 4 : 0));
        if (is_word(word, choices[i]) || (renamed && is_word(word, old))) {
            return i;
        }
    }
    return -1;
}

// A single value is a range that starts and ends with the same number.
static bool read_setting(Graph *graph, int index, const Token *name, const Token *word, double from, double to,
    uint32_t seed, ReadError *error)
{
    const NodeInfo *info = node_info(graph->nodes[index].kind);
    int setting = find_setting(info, word);
    // In older files, the canvas is always square and has a single setting.
    if (graph->nodes[index].kind == NODE_OUTPUT && is_word(word, "canvas") && graph_set(graph, index, 1, from)) {
        setting = 0;
    }
    if (setting < 0) {
        return fail(error, word->line, "%s has no setting called \"%.*s\"", info->name, word->length, word->start);
    }
    const SettingInfo *limits = &info->settings[setting];
    if (limits->painting) {
        from = to = find_painting(from);
    }
    const bool from_fits = graph_set(graph, index, setting, from);
    if (!from_fits || !graph_set(graph, index, setting, to)) {
        return fail(error, word->line, "%s of %s must be from %g to %g, not %g", limits->name, info->name,
            limits->min, limits->max, from_fits ? to : from);
    }
    if (from > to) {
        return fail(error, word->line, "%s must start with the smaller number: %g to %g", limits->name, to, from);
    }
    if (from < to && variation_is_possible(graph->nodes[index].kind, setting)) {
        graph->nodes[index].ranges[setting] = (Range){true, (float)from, (float)to};
    }
    return graph_set(graph, index, setting, seed_pick(seed, name->start, name->length, setting, from, to));
}

// What comes from outside of its group is a dot there.
static void set_open(Graph *graph, int index, int input)
{
    Node *node = &graph->nodes[index];
    const bool outside = node->group != NO_NODE && graph_box(graph, node->inputs[input], node->group) == NO_NODE;
    node->open[input] = node->open[input] || outside;
}

static bool read_input(Graph *graph, int index, int input, const Token *word, ReadError *error)
{
    static const char *const types[] = {"a part", "an object", "an image", "an axis"};
    const int from = find_node(graph, index, word);
    const NodeInfo *info = node_info(graph->nodes[index].kind);
    const int setting = find_setting(info, word);
    if (from == NO_NODE && setting >= 0 && info->settings[setting].choices != NULL) {
        return fail(error, word->line, "\"%.*s\" needs one of its choices after it, such as %s", word->length,
            word->start, info->settings[setting].choices[0]);
    }
    if (from == NO_NODE && setting >= 0) {
        return fail(error, word->line, "\"%.*s\" needs a number after it", word->length, word->start);
    }
    if (from == NO_NODE) {
        return fail(error, word->line, "there is no node called \"%.*s\" above this line", word->length, word->start);
    }
    if (input >= info->input_count) {
        return fail(error, word->line, "\"%.*s\" is one node too many for %s", word->length, word->start, info->name);
    }
    if (graph_connect(graph, from, index, input)) {
        set_open(graph, index, input);
        return true;
    }
    return fail(error, word->line, "%s needs %s here, but \"%.*s\" is %s", info->name, types[info->inputs[input]],
            word->length, word->start, types[node_info(graph->nodes[from].kind)->output]);
}

// Reads the rest of a line that starts with this name.
// Returns SIDE_NONE if this is not the name of a side.
static Side find_side(const Token *word)
{
    static const char *const sides[] = {"above", "below", "left of", "right of", "on"};
    for (int i = 0; i < 5; i++) {
        if (is_word(word, sides[i])) {
            return (Side)(SIDE_ABOVE + i);
        }
    }
    return SIDE_NONE;
}

// Attaches the last object of a Combine to an earlier one, so there can't be a loop.
static bool read_attachment(Graph *graph, int index, int input, const Token *side, const Token *word,
    ReadError *error)
{
    Node *node = &graph->nodes[index];
    const int other = find_node(graph, index, word);
    int to = 0;
    while (to < input && (other == NO_NODE || node->inputs[to] != other)) {
        to++;
    }
    node->attached[input].side = find_side(side);
    node->attached[input].to = to;
    return to < input
        || fail(error, word->line, "\"%.*s\" must come earlier in this Combine, because \"%.*s\" needs it",
            word->length, word->start, side->length, side->start);
}

// Shows "small_blade" as "Small blade".
static bool read_name(Graph *graph, int index, const Token *word, ReadError *error)
{
    char name[NODE_NAME_SIZE] = "";
    if (word->length < NODE_NAME_SIZE) {
        memcpy(name, word->start, (size_t)word->length);
        name[0] = name[0] >= 'a' && name[0] <= 'z' ? (char)(name[0] - 'a' + 'A') : name[0];
        for (int i = 1; i < word->length - 1; i++) {
            name[i] = name[i] == '_' ? ' ' : name[i];
        }
    }
    return graph_rename(graph, index, name)
        || fail(error, word->line, "the name \"%.*s\" is longer than %d letters", word->length, word->start,
            NODE_NAME_SIZE - 1);
}

static bool read_node(Graph *graph, int group, const Token *name, Reader *reader, uint32_t seed, ReadError *error)
{
    if (name->kind != TOKEN_WORD) {
        return fail(error, name->line, "a line must start with a name");
    }
    if (token_read(reader).kind != TOKEN_EQUALS) {
        return fail(error, name->line, "there must be a = after \"%.*s\"", name->length, name->start);
    }
    const Token word = token_read(reader);
    if (word.kind != TOKEN_WORD) {
        return fail(error, name->line, "after the = there must be a kind of node, such as Rectangle");
    }
    int kind = 0;
    while (kind < NODE_KIND_COUNT && !is_word(&word, node_info((NodeKind)kind)->name)) {
        kind++;
    }
    if (kind == NODE_KIND_COUNT) {
        return fail(error, name->line, "there is no kind of node called \"%.*s\"", word.length, word.start);
    }
    if (kind == NODE_OUTPUT && group != NO_NODE) {
        return fail(error, name->line, "Output can't be inside of a Group, because it shows the picture");
    }
    if (find_inside(graph, group, name) != NO_NODE) {
        return fail(error, name->line, "there is already a node called \"%.*s\"", name->length, name->start);
    }
    const int index = graph_add(graph, (NodeKind)kind);
    if (index == NO_NODE) {
        return fail(error, name->line, "there can't be more than %d nodes", GRAPH_MAX_NODES);
    }

    graph->nodes[index].group = group;
    if (!read_name(graph, index, name, error)) {
        return false;
    }

    int inputs = 0;
    Token token = token_read(reader);
    while (token.kind == TOKEN_WORD || token.kind == TOKEN_FREE) {
        if (token.kind == TOKEN_FREE) {
            if (inputs++ >= node_info((NodeKind)kind)->input_count) {
                return fail(error, name->line, "there is one ? too many for %s", node_info((NodeKind)kind)->name);
            }
            token = token_read(reader);
            continue;
        }
        // A word is a setting if a number or one of its choices follows it. Otherwise it is a node.
        const Token next = token_read(reader);
        const int choice = next.kind == TOKEN_WORD ? find_choice(node_info((NodeKind)kind), &token, &next) : -1;
        const bool attachable = kind == NODE_COMBINE && inputs > 0 && find_node(graph, index, &token) == NO_NODE;
        if (attachable && next.kind == TOKEN_WORD && find_side(&token) != SIDE_NONE) {
            if (!read_attachment(graph, index, inputs - 1, &token, &next, error)) {
                return false;
            }
            token = token_read(reader);
        } else if (attachable && next.kind == TOKEN_NUMBER && is_word(&token, "distance")) {
            graph->nodes[index].attached[inputs - 1].distance = next.number;
            token = token_read(reader);
        } else if (attachable && next.kind == TOKEN_NUMBER && is_word(&token, "shift")) {
            graph->nodes[index].attached[inputs - 1].shift = next.number;
            token = token_read(reader);
        } else if (choice >= 0) {
            if (!read_setting(graph, index, name, &token, choice, choice, seed, error)) {
                return false;
            }
            token = token_read(reader);
        } else if (next.kind == TOKEN_NUMBER) {
            const Token setting = token;
            double to = next.number;
            token = token_read(reader);
            if (token.kind == TOKEN_WORD && is_word(&token, "to")) {
                const Token end = token_read(reader);
                if (end.kind != TOKEN_NUMBER) {
                    return fail(error, name->line, "\"to\" needs a number after it");
                }
                to = end.number;
                token = token_read(reader);
            }
            if (!read_setting(graph, index, name, &setting, next.number, to, seed, error)) {
                return false;
            }
        } else {
            if (!read_input(graph, index, inputs++, &token, error)) {
                return false;
            }
            token = next;
        }
    }
    if (token.kind != TOKEN_LINE_END && token.kind != TOKEN_TEXT_END) {
        return fail(error, name->line, "there is something that is not a node or a setting");
    }
    // Not simply kind, because an input may have changed it.
    const NodeInfo *info = node_info(graph->nodes[index].kind);
    // An axis comes last, and can be left out.
    const bool axis = info->input_count > 0 && info->inputs[info->input_count - 1] == VALUE_AXIS;
    const int least = info == node_info(NODE_TILESET) ? 1 : info->input_count - axis;
    // Combine takes any number of objects.
    return info == node_info(NODE_COMBINE) || (inputs >= least && inputs <= info->input_count)
        || fail(error, name->line, "%s needs %d node%s, not %d", info->name, least, least == 1 ? "" : "s", inputs);
}

static bool is_line_end(const Token *token)
{
    return token->kind == TOKEN_LINE_END || token->kind == TOKEN_TEXT_END;
}

// Tells whether a line starts with this word, and doesn't make a node with that name.
static bool is_command(const Token *token, const char *word, Reader ahead)
{
    return token->kind == TOKEN_WORD && is_word(token, word) && token_read(&ahead).kind != TOKEN_EQUALS;
}

// Reads the rest of a line such as "show bar width height".
static bool read_show(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const Token name = token_read(reader);
    Token word = token_read(reader);
    if (group == NO_NODE || name.kind != TOKEN_WORD || word.kind != TOKEN_WORD) {
        return fail(error, name.line, "\"show\" must be inside of a Group, with a node and its settings after it");
    }
    const int index = find_inside(graph, group, &name);
    if (index == NO_NODE) {
        return fail(error, name.line, "there is no node called \"%.*s\" in this Group above this line", name.length,
            name.start);
    }
    const NodeInfo *info = node_info(graph->nodes[index].kind);
    for (; word.kind == TOKEN_WORD; word = token_read(reader)) {
        const int setting = find_setting(info, &word);
        if (setting < 0) {
            return fail(error, name.line, "%s has no setting called \"%.*s\"", info->name, word.length, word.start);
        }
        graph->nodes[index].shown[setting] = true;
    }
    return is_line_end(&word)
        || fail(error, name.line, "after \"show\" there can only be a node and its settings");
}

// Returns the input of a Combine that has this number in a file, where they start with 1.
// Returns -1 if nothing is connected there.
static int find_row(const Graph *graph, int index, const Token *number)
{
    const bool usable = index != NO_NODE && graph->nodes[index].kind == NODE_COMBINE && number->kind == TOKEN_NUMBER
        && number->number >= 1 && number->number <= NODE_MAX_INPUTS;
    const int row = usable ? (int)number->number - 1 : -1;
    return usable && graph->nodes[index].inputs[row] != NO_NODE ? row : -1;
}

// Reads the name of a node of this group. After a group, there can be a node inside of it, as in "blade tip".
// Next is what comes after that. Returns NO_NODE if there is no such node.
static int read_path(const Graph *graph, int group, Reader *reader, Token *next)
{
    int index = group;
    *next = token_read(reader);
    if (next->kind != TOKEN_WORD) {
        return NO_NODE;
    }
    do {
        index = find_inside(graph, index, next);
        *next = token_read(reader);
    } while (index != NO_NODE && graph->nodes[index].kind == NODE_GROUP && next->kind == TOKEN_WORD);
    return index;
}

// Reads the rest of a line such as "hide blade" or "hide sword 2".
static bool read_hide(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token next;
    const int index = read_path(graph, group, reader, &next);
    const bool whole = is_line_end(&next);
    const int row = find_row(graph, index, &next);
    next = whole ? next : token_read(reader);
    if (index == NO_NODE || (!whole && row < 0) || !is_line_end(&next)) {
        return fail(error, line, "\"hide\" needs a node above this line, or a Combine and the number of an object");
    }
    *(whole ? &graph->nodes[index].hidden : &graph->nodes[index].hidden_inputs[row]) = true;
    return true;
}

// Reads the rest of a line such as "place blade 120 -40".
static bool read_place(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token x;
    const int index = read_path(graph, group, reader, &x);
    const Token y = token_read(reader), end = token_read(reader);
    if (index == NO_NODE || x.kind != TOKEN_NUMBER || y.kind != TOKEN_NUMBER || !is_line_end(&end)) {
        return fail(error, line, "\"place\" needs a node above this line and two numbers after it");
    }
    Node *node = &graph->nodes[index];
    node->placed = true;
    node->x = x.number;
    node->y = y.number;
    return true;
}

// Reads the rest of a line such as "points tail -8 4 0 0 corner 8 4".
static bool read_points(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token token;
    const int index = read_path(graph, group, reader, &token);
    if (index == NO_NODE || graph->nodes[index].kind != NODE_CURVE) {
        return fail(error, line, "\"points\" needs a Curve above this line");
    }
    Node *node = &graph->nodes[index];
    node->point_count = 0;
    while (token.kind == TOKEN_NUMBER && node->point_count < NODE_MAX_POINTS) {
        const double right = token.number;
        token = token_read(reader);
        if (token.kind != TOKEN_NUMBER) {
            break;
        }
        CurvePoint point = {{right, token.number}, false};
        token = token_read(reader);
        if (token.kind == TOKEN_WORD && is_word(&token, "corner")) {
            point.corner = true;
            token = token_read(reader);
        }
        node->points[node->point_count++] = point;
    }
    return (node->point_count >= 2 && is_line_end(&token))
        || fail(error, line, "\"points\" needs 2 to %d points after the name, with two numbers for each",
            NODE_MAX_POINTS);
}

// Reads a line such as "write title "Game over"". After a group, it is the file that it came from. A \ makes a " or
// another \ part of the text.
static bool read_text(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token token;
    const int index = read_path(graph, group, reader, &token);
    if (index == NO_NODE || (graph->nodes[index].kind != NODE_TEXT && graph->nodes[index].kind != NODE_GROUP)) {
        return fail(error, line, "\"write\" needs a Text or a Group above this line");
    }
    char *text = graph->nodes[index].text;
    const char *next = token.start;
    const bool starts = *next == '"';
    int length = 0;
    for (next += starts; starts && *next != '"' && *next != '\n' && *next != '\0'; next++) {
        next += *next == '\\' && next[1] != '\0';
        if (length + 1 < NODE_TEXT_SIZE) {
            text[length++] = *next;
        }
    }
    text[length] = '\0';
    if (!starts || *next != '"') {
        return fail(error, line, "\"write\" needs a text between two \"");
    }
    *reader = (Reader){next + 1, line};
    token = token_read(reader);
    return is_line_end(&token) || fail(error, line, "Nothing can come after the text");
}

// Reads the rest of a line such as "painting 1 -2 -2 4 3 16711680 1 -1".
static bool read_painting(Graph *graph, int group, Reader *reader, ReadError *error)
{
    (void)graph;
    (void)group;
    const int line = reader->line;
    double places[4]; // Its number, left, top and the width.
    for (int i = 0; i < 4; i++) {
        const Token token = token_read(reader);
        places[i] = token.kind == TOKEN_NUMBER ? token.number : NAN;
    }
    if (places[0] != paintings.count + 1) {
        return fail(error, line, "the number of this painting must be %d", paintings.count + 1);
    }
    Color *pixels = calloc(PAINTING_MAX_SIZE * PAINTING_MAX_SIZE, sizeof(Color));
    int *larger = realloc(paintings.numbers, (size_t)(paintings.count + 1) * sizeof(int));
    paintings.numbers = larger != NULL ? larger : paintings.numbers;
    bool fits = pixels != NULL && larger != NULL && fabs(places[1]) <= PAINTING_MAX_SIZE
        && fabs(places[2]) <= PAINTING_MAX_SIZE && places[3] >= 1 && places[3] <= PAINTING_MAX_SIZE;
    const int width = fits ? (int)places[3] : 1;
    int count = 0;
    Token token = token_read(reader);
    while (fits && token.kind == TOKEN_NUMBER) {
        const Token color = token_read(reader);
        fits = token.number >= 1 && token.number <= width * PAINTING_MAX_SIZE - count && color.kind == TOKEN_NUMBER
            && color.number >= -1 && color.number <= 0xFFFFFF;
        for (int i = fits ? (int)token.number : 0; i > 0; i--) {
            const int number = (int)color.number;
            pixels[count++] = number < 0 ? (Color){0}
                : (Color){(uint8_t)(number / 65536), (uint8_t)(number / 256 % 256), (uint8_t)(number % 256), 255};
        }
        token = token_read(reader);
    }
    fits = fits && is_line_end(&token) && count > 0 && count % width == 0;
    const int number = fits ? painting_add((int)places[1], (int)places[2], width, count / width, pixels) : -1;
    free(pixels);
    if (number < 0) {
        return fail(error, line, "a painting needs left, top, width, and then a number of pixels and their color");
    }
    paintings.numbers[paintings.count++] = number;
    return true;
}

// Reads the rest of a line such as "palette 1710124 6110045".
static bool read_palette(Graph *graph, int group, Reader *reader, ReadError *error)
{
    (void)group;
    const int line = reader->line;
    Token token = token_read(reader);
    graph->color_count = 0;
    while (token.kind == TOKEN_NUMBER && graph->color_count < GRAPH_MAX_COLORS && token.number >= 0
        && token.number <= 0xFFFFFF && token.number == floor(token.number)) {
        graph->colors[graph->color_count++] = (int)token.number;
        token = token_read(reader);
    }
    return (graph->color_count > 0 && is_line_end(&token))
        || fail(error, line, "\"palette\" needs 1 to %d colors from 0 to %d", GRAPH_MAX_COLORS, 0xFFFFFF);
}

// The same for "colors 1710124 6110045", which doesn't limit the picture.
static bool read_colors(Graph *graph, int group, Reader *reader, ReadError *error)
{
    graph->only_offered = true;
    return read_palette(graph, group, reader, error);
}

// Reads the rest of a line such as "vary blade height 14 26".
static bool read_range(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token word;
    const int index = read_path(graph, group, reader, &word);
    const int setting = index != NO_NODE && word.kind == TOKEN_WORD
        ? find_setting(node_info(graph->nodes[index].kind), &word) : -1;
    if (setting < 0 || !variation_is_possible(graph->nodes[index].kind, setting)) {
        return fail(error, line, "\"vary\" needs a node above this line, and one of its settings");
    }
    const Token from = token_read(reader), to = token_read(reader), end = token_read(reader);
    const SettingInfo *info = &node_info(graph->nodes[index].kind)->settings[setting];
    // Nodraw makes some colors itself if they are -1, but there is nothing between that and another color.
    const double least = info->color ? 0 : info->min;
    if (from.kind != TOKEN_NUMBER || to.kind != TOKEN_NUMBER || !is_line_end(&end) || from.number < least
        || to.number < least || from.number > info->max || to.number > info->max
        || (!info->color && from.number > to.number)) {
        return fail(error, line, "\"vary\" needs two numbers from %g to %g, the smaller one first", least, info->max);
    }
    graph->nodes[index].ranges[setting] = (Range){true, (float)from.number, (float)to.number};
    return true;
}

// Reads the rest of a line such as "keys arm degrees 1 0 4 90 even" or "keys tail point 2 1 -8 4 6 -8 6".
static bool read_keys(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token token;
    const int index = read_path(graph, group, reader, &token);
    if (index == NO_NODE || token.kind != TOKEN_WORD) {
        return fail(error, line, "\"keys\" needs a node above this line and one of its settings");
    }
    Node *node = &graph->nodes[index];
    int setting = is_word(&token, "eye") ? OWN_EYE : find_setting(node_info(node->kind), &token);
    if (node->kind == NODE_CURVE && is_word(&token, "point")) {
        token = token_read(reader);
        const bool exists = token.kind == TOKEN_NUMBER && token.number >= 1 && token.number <= node->point_count;
        setting = exists ? KEY_POINT + (int)token.number - 1 : -1;
    }
    if (setting < 0 || node->kind == NODE_OUTPUT) {
        return fail(error, line, "%s has nothing with this name that can have keys", node_info(node->kind)->name);
    }
    const bool simple = setting < NODE_MAX_SETTINGS;
    const SettingInfo *info = &node_info(node->kind)->settings[simple ? setting : 0];
    token = token_read(reader);
    do {
        double numbers[3] = {0};
        for (int i = 0; i < (setting >= KEY_POINT ? 3 : 2); i++) {
            if (token.kind != TOKEN_NUMBER) {
                return fail(error, line, "\"keys\" needs a frame and a value for every key");
            }
            numbers[i] = token.number;
            token = token_read(reader);
        }
        Key key = {(short)setting, (short)(numbers[0] - 1), KEY_SMOOTH, (float)numbers[1], (float)numbers[2]};
        if (token.kind == TOKEN_WORD && (is_word(&token, "even") || is_word(&token, "jump"))) {
            key.way = is_word(&token, "even") ? KEY_EVEN : KEY_JUMP;
            token = token_read(reader);
        }
        if (simple && info->painting) {
            key.value = (float)find_painting(numbers[1]);
        }
        if (!(numbers[0] >= 1 && numbers[0] <= 64) || (simple && (key.value < info->min || key.value > info->max))) {
            return fail(error, line, "a frame must be from 1 to 64, and a value must fit to its setting");
        }
        if (!key_set(node, key)) {
            return fail(error, line, "%s has more than %d keys", node->name, NODE_MAX_KEYS);
        }
    } while (!is_line_end(&token));
    return true;
}

// Reads the rest of a line such as "attach sword 2 above 1 distance 3 shift 2".
static bool read_attach(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token number;
    const int index = read_path(graph, group, reader, &number);
    const Token side = token_read(reader), other = token_read(reader);
    Token next = token_read(reader);
    const int row = find_row(graph, index, &number);
    Attachment attachment = {.side = side.kind == TOKEN_WORD ? find_side(&side) : SIDE_NONE};
    attachment.to = find_row(graph, index, &other);
    bool complete = true;
    for (int i = 0; complete && i < 2; i++) {
        if (next.kind == TOKEN_WORD && is_word(&next, i == 0 ? "distance" : "shift")) {
            next = token_read(reader);
            complete = next.kind == TOKEN_NUMBER;
            *(i == 0 ? &attachment.distance : &attachment.shift) = next.number;
            next = token_read(reader);
        }
    }
    complete = complete && is_line_end(&next) && attachment.side != SIDE_NONE;
    return (complete && graph_attach(graph, index, row, attachment))
        || fail(error, line, "\"attach\" needs a Combine and two of its objects, such as: attach sword 2 above 1");
}

// Returns the input that has this number in a file, or -1 if the node doesn't have it.
static int find_input(const Graph *graph, int index, const Token *number)
{
    return index != NO_NODE && number->kind == TOKEN_NUMBER && number->number >= 1
            && number->number <= node_info(graph->nodes[index].kind)->input_count
        ? (int)number->number - 1 : -1;
}

// Reads the rest of a line such as "connect turned 1 blade tip".
static bool read_connect(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token number, end;
    const int index = read_path(graph, group, reader, &number), input = find_input(graph, index, &number);
    int from = input >= 0 ? read_path(graph, group, reader, &end) : NO_NODE;
    from = from != NO_NODE && is_line_end(&end) ? graph_result(graph, from) : NO_NODE;
    if (from == NO_NODE || !graph_connect(graph, from, index, input)) {
        return fail(error, line, "\"connect\" needs a node, the number of a dot, and a node that fits there");
    }
    set_open(graph, index, input);
    return true;
}

// Reads the rest of a line such as "open sword 3".
static bool read_open(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token number;
    const int index = read_path(graph, group, reader, &number), input = find_input(graph, index, &number);
    const Token end = token_read(reader);
    if (input < 0 || !is_line_end(&end) || graph->nodes[index].group == NO_NODE) {
        return fail(error, line, "\"open\" must be inside of a Group, with a node and the number of a dot after it");
    }
    graph->nodes[index].open[input] = true;
    return true;
}

// Reads the rest of a line such as "result steel".
static bool read_result(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token end;
    const int index = group != NO_NODE ? read_path(graph, group, reader, &end) : NO_NODE;
    const int result = index != NO_NODE ? graph_result(graph, index) : NO_NODE;
    if (result == NO_NODE || !is_line_end(&end)) {
        return fail(error, line, "\"result\" must be inside of a Group, with a node above this line after it");
    }
    graph->nodes[group].result = result;
    return true;
}

// Reads the rest of a line such as "own guard plank width eye".
static bool read_own(Graph *graph, int group, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token word;
    const int index = read_path(graph, group, reader, &word);
    bool known = index != NO_NODE && word.kind == TOKEN_WORD;
    while (known && word.kind == TOKEN_WORD) {
        const int setting = is_word(&word, "eye") ? OWN_EYE
            : is_word(&word, "points")            ? OWN_POINTS
                                                  : find_setting(node_info(graph->nodes[index].kind), &word);
        known = setting >= 0;
        graph->nodes[index].own[known ? setting : 0] |= known;
        word = token_read(reader);
    }
    return (known && is_line_end(&word)) || fail(error, line, "\"own\" needs a node and its settings after it");
}

// Reads the rest of a line such as "from guard_2 plank = guard plank".
static bool read_from(Graph *graph, const Graph *originals, Reader *reader, ReadError *error)
{
    const int line = reader->line;
    Token next;
    const int index = read_path(graph, NO_NODE, reader, &next);
    const int original = next.kind == TOKEN_EQUALS ? read_path(originals, NO_NODE, reader, &next) : NO_NODE;
    if (index == NO_NODE || original == NO_NODE || !is_line_end(&next)
        || graph->nodes[index].kind != originals->nodes[original].kind) {
        return fail(error, line, "\"from\" needs a node, a = and an original of the same kind");
    }
    for (int i = original; graph == originals && i != NO_NODE; i = originals->nodes[i].original) {
        if (i == index) {
            return fail(error, line, "%s can't be copied from itself", graph->nodes[index].name);
        }
    }
    graph->nodes[index].original = original;
    return true;
}

bool graph_read(Graph *graph, const char *text, uint32_t seed, ReadError *error)
{
    // Too big for the stack on Windows.
    Graph *originals = malloc(sizeof(Graph));
    if (originals == NULL) {
        return fail(error, 0, "there is not enough memory");
    }
    const bool read = graph_read_all(graph, originals, text, seed, error);
    for (int i = 0; i < graph->count; i++) {
        graph->nodes[i].original = NO_NODE;
    }
    free(originals);
    return read;
}

bool graph_read_all(Graph *graph, Graph *originals, const char *text, uint32_t seed, ReadError *error)
{
    // (Graph){0} would first be made on the stack, which is too small for that on Windows.
    memset(graph, 0, sizeof(*graph));
    memset(originals, 0, sizeof(*originals));
    Graph *const picture = graph;
    int originals_line = 0;
    paintings.count = 0;
    *error = (ReadError){0};
    enum { COMMAND_COUNT = 15 };
    static const struct {
        const char *word;
        bool (*read)(Graph *graph, int group, Reader *reader, ReadError *error);
    } commands[COMMAND_COUNT] = {{"show", read_show}, {"hide", read_hide}, {"place", read_place},
        {"attach", read_attach}, {"connect", read_connect}, {"open", read_open}, {"result", read_result},
        {"own", read_own}, {"points", read_points}, {"write", read_text}, {"vary", read_range},
        {"palette", read_palette}, {"painting", read_painting}, {"keys", read_keys},
        {"colors", read_colors}};
    // The innermost group that hasn't ended yet.
    int group = NO_NODE, first_line[GRAPH_MAX_NODES];
    Reader reader = {text, 1};
    for (Token token = token_read(&reader); token.kind != TOKEN_TEXT_END; token = token_read(&reader)) {
        if (token.kind == TOKEN_LINE_END) {
            continue;
        }
        int command = 0;
        while (command < COMMAND_COUNT && !is_command(&token, commands[command].word, reader)) {
            command++;
        }
        if (command < COMMAND_COUNT) {
            if (!commands[command].read(graph, group, &reader, error)) {
                return false;
            }
        } else if (group == NO_NODE && is_command(&token, "from", reader)) {
            if (!read_from(graph, originals, &reader, error)) {
                return false;
            }
        } else if (group == NO_NODE && originals_line == 0 && is_command(&token, "originals", reader)) {
            originals_line = token.line;
            graph = originals;
        } else if (group == NO_NODE && graph == originals && is_command(&token, "end", reader)) {
            graph = picture;
        } else if (is_command(&token, "end", reader)) {
            if (group == NO_NODE) {
                return fail(error, token.line, "there is no Group that could end here");
            }
            graph->nodes[group].result = graph_result(graph, group);
            group = graph->nodes[group].group;
        } else {
            const int index = graph->count;
            if (!read_node(graph, group, &token, &reader, seed, error)) {
                return false;
            }
            if (graph == originals && graph->nodes[index].kind == NODE_OUTPUT) {
                return fail(error, token.line, "Output can't be an original, because it shows the picture");
            }
            first_line[index] = token.line;
            group = graph->nodes[index].kind == NODE_GROUP ? index : group;
        }
    }
    animation_show(picture, animation_timing(picture), 0);
    if (group == NO_NODE && graph == originals) {
        return fail(error, originals_line, "\"originals\" needs an \"end\" after the last one");
    }
    return group == NO_NODE
        || fail(error, first_line[group], "%s needs an \"end\" after its last node", graph->nodes[group].name);
}
