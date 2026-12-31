// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_TOKEN_H
#define NODRAW_TOKEN_H

typedef enum {
    TOKEN_WORD,
    TOKEN_NUMBER,
    TOKEN_EQUALS,
    TOKEN_LINE_END,
    TOKEN_TEXT_END,
    TOKEN_WRONG, // Something that can't be in a graph file.
    TOKEN_FREE,  // A ?, for a dot without a line.
} TokenKind;

// Start points into the text that was read, so that text must be kept.
typedef struct {
    TokenKind kind;
    const char *start;
    int length;
    double number; // Only used by TOKEN_NUMBER.
    int line;
} Token;

// Before the first token, set next to the start of the text and line to 1.
typedef struct {
    const char *next;
    int line;
} Reader;

// Gives the next word, number or sign. Spaces are skipped, and so is
// everything from a # to the end of the line.
Token token_read(Reader *reader);

#endif
