// SPDX-License-Identifier: GPL-3.0-or-later
#include "token.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

// Writes one sign for each token: w for a word, n for a number, / for a line
// end, . for the end of the text, f for a free dot, and ? for something wrong.
static void check_kinds(const char *text, const char *expected, const char *description)
{
    char kinds[32] = {0};
    Reader reader = {text, 1};
    Token token = {0};
    for (int i = 0; i < 31 && token.kind != TOKEN_TEXT_END; i++) {
        token = token_read(&reader);
        kinds[i] = "wn=/.?f"[token.kind];
    }
    printf("%-8s ", kinds);
    check(strcmp(kinds, expected) == 0, description);
}

static void check_number(const char *text, double expected)
{
    Reader reader = {text, 1};
    const Token token = token_read(&reader);
    printf("%s = %g ", text, token.number);
    check(token.kind == TOKEN_NUMBER && token.number == expected && *reader.next == '\0', "is read exactly");
}

static void check_wrong(const char *text)
{
    Reader reader = {text, 1};
    printf("%s ", text);
    check(token_read(&reader).kind == TOKEN_WRONG, "is not a number");
}

int main(void)
{
    const char *text = "sword = Combine blade guard\n# A comment\nturned = Rotate sword degrees -45";
    Reader reader = {text, 1};
    Token token = token_read(&reader);
    check(token.start == text && token.length == 5, "the first word is sword");
    while (token.kind != TOKEN_TEXT_END) {
        if (token.kind == TOKEN_NUMBER) {
            printf("line %d: number %g\n", token.line, token.number);
        } else if (token.kind != TOKEN_LINE_END) {
            printf("line %d: %.*s\n", token.line, token.length, token.start);
        }
        token = token_read(&reader);
    }
    check(token.line == 3, "the text has 3 lines");
    check(token_read(&reader).kind == TOKEN_TEXT_END, "after the end there is nothing more");

    check_kinds("a = B c", "w=ww.", "words and signs are recognised");
    check_kinds("a=B1 _c\td", "w=www.", "spaces around signs don't matter");
    check_kinds("a # b = c\nd", "w/w.", "a comment ends with its line");
    check_kinds("a # b", "w.", "a comment can end the text");
    check_kinds("a\r\nb\n\n", "w/w//.", "Windows line ends work too");
    check_kinds("", ".", "an empty text is allowed");
    check_kinds("a ! b", "w?w.", "an unknown sign is reported");
    check_kinds("a = B ? c", "w=wfw.", "a ? is a free dot");
    check_kinds("\xC3\xA9", "??.", "letters with accents are not supported");
    check_kinds("a = B c 1 d 2.5#e", "w=wwnwn.", "numbers stand between words");

    check_number("26", 26);
    check_number("0.1", 0.1);
    check_number("-12.50", -12.5);
    check_number("007", 7);
    check_wrong("-");
    check_wrong("--1");
    check_wrong(".5");
    check_wrong("5.");
    check_wrong("1.2.3");
    check_wrong("12px");
    return failures == 0 ? 0 : 1;
}
