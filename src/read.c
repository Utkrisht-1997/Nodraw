// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"

#include "token.h"

#include <stdarg.h>
#include <stdio.h>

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

// Reads the rest of a line that starts with this name.
static bool read_node(Graph *graph, const Token *name, Reader *reader, ReadError *error)
{
    if (name->kind != TOKEN_WORD) {
        return fail(error, name->line, "a line must start with a name");
    }
    if (token_read(reader).kind != TOKEN_EQUALS) {
        return fail(error, name->line, "there must be a = after \"%.*s\"", name->length, name->start);
    }
    const Token word = token_read(reader);
    if (word.kind != TOKEN_WORD) {
        return fail(error, name->line, "after the = there must be a kind of node, such as Blade");
    }
    int kind = 0;
    while (kind < NODE_KIND_COUNT && !is_word(&word, node_info((NodeKind)kind)->name)) {
        kind++;
    }
    if (kind == NODE_KIND_COUNT) {
        return fail(error, name->line, "there is no kind of node called \"%.*s\"", word.length, word.start);
    }
    if (graph_add(graph, (NodeKind)kind) == NO_NODE) {
        return fail(error, name->line, "there can't be more than %d nodes", GRAPH_MAX_NODES);
    }

    const Token end = token_read(reader);
    return end.kind == TOKEN_LINE_END || end.kind == TOKEN_TEXT_END
        || fail(error, name->line, "there is something after \"%.*s\" that can't be there", word.length, word.start);
}

bool graph_read(Graph *graph, const char *text, ReadError *error)
{
    *graph = (Graph){0};
    *error = (ReadError){0};
    Reader reader = {text, 1};
    for (Token token = token_read(&reader); token.kind != TOKEN_TEXT_END; token = token_read(&reader)) {
        if (token.kind != TOKEN_LINE_END && !read_node(graph, &token, &reader, error)) {
            return false;
        }
    }
    return true;
}
