// SPDX-License-Identifier: GPL-3.0-or-later
#include "token.h"

#include <stdbool.h>
#include <stddef.h>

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

// Returns where the number ends, or NULL if it isn't written properly.
static const char *read_number(const char *text, double *number)
{
    const bool negative = *text == '-';
    text += negative;
    if (!is_digit(*text)) {
        return NULL;
    }
    double digits = 0, divide_by = 1;
    for (; is_digit(*text); text++) {
        digits = digits * 10 + (*text - '0');
    }
    if (*text == '.') {
        text++;
        if (!is_digit(*text)) {
            return NULL;
        }
        for (; is_digit(*text); text++) {
            digits = digits * 10 + (*text - '0');
            divide_by *= 10;
        }
    }
    *number = (negative ? -digits : digits) / divide_by;
    return is_letter(*text) || *text == '.' ? NULL : text;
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
    } else if (*start == '?') {
        token.kind = TOKEN_FREE;
    } else if (is_letter(*start)) {
        token.kind = TOKEN_WORD;
        while (is_letter(*end) || is_digit(*end)) {
            end++;
        }
    } else if (is_digit(*start) || *start == '-') {
        const char *number_end = read_number(start, &token.number);
        if (number_end != NULL) {
            token.kind = TOKEN_NUMBER;
            end = number_end;
        }
    }

    token.length = (int)(end - start);
    reader->next = end;
    return token;
}
