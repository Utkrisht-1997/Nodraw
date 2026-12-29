// SPDX-License-Identifier: GPL-3.0-or-later
#include "token.h"

#include <stdbool.h>

static bool is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool is_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static const char *skip_spaces(const char *text)
{
    // Windows ends its lines with \r\n.
    while (*text == ' ' || *text == '\t' || *text == '\r') {
        text++;
    }
    if (*text == '#') {
        while (*text != '\n' && *text != '\0') {
            text++;
        }
    }
    return text;
}

Token token_read(Reader *reader)
{
    const char *start = skip_spaces(reader->next);
    const char *end = start + 1;
    Token token = {.kind = TOKEN_WRONG, .start = start, .line = reader->line};

    if (*start == '\0') {
        token.kind = TOKEN_TEXT_END;
        end = start;
    } else if (*start == '\n') {
        token.kind = TOKEN_LINE_END;
        reader->line++;
    } else if (*start == '=') {
        token.kind = TOKEN_EQUALS;
    } else if (is_letter(*start)) {
        token.kind = TOKEN_WORD;
        while (is_letter(*end) || is_digit(*end)) {
            end++;
        }
    }

    token.length = (int)(end - start);
    reader->next = end;
    return token;
}
