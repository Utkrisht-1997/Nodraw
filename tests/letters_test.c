// SPDX-License-Identifier: GPL-3.0-or-later
#include "letters.h"
#include "read.h"
#include "write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static void check_shapes(void)
{
    for (int letter = LETTER_FIRST; letter <= LETTER_LAST + 1; letter++) {
        Shape shapes[LETTER_MAX_PARTS];
        const int count = letter_shapes((char)letter, 1, shapes);
        bool right = count <= LETTER_MAX_PARTS && letter_width((char)letter) <= 6;
        for (int i = 0; i < 8 * LETTER_HEIGHT; i++) {
            const int x = i % 8, y = i / 8;
            bool inside = false;
            for (int j = 0; j < count; j++) {
                right = right && shapes[j].count < SHAPE_MAX_POINTS;
                inside = inside || shape_contains(&shapes[j], (Point){x + 0.5, y + 0.5});
            }
            right = right && inside == letter_has_pixel((char)letter, x, y);
        }
        if (!right) {
            printf("FAILED: the letter %c has the wrong shape\n", letter);
            failures++;
        }
    }
}

static void check_file(const char *line, const char *expected)
{
    static Graph graph;
    ReadError error = {0};
    char text[200];
    snprintf(text, sizeof(text), "t = Text\n%s\no = Output t\n", line);
    const bool read = graph_read(&graph, text, 0, &error);
    if (expected == NULL) {
        check(!read && error.line == 2, line);
        return;
    }
    check(read && strcmp(graph.nodes[0].text, expected) == 0, line);
    char *written = graph_write(&graph, NULL);
    check(written != NULL && graph_read(&graph, written, 0, &error) && strcmp(graph.nodes[0].text, expected) == 0,
        "and it stays the same after saving");
    free(written);
}

int main(void)
{
    check_shapes();
    check_file("write t \"Hello # = 5\" # A comment", "Hello # = 5");
    check_file("write t \"a \\\"b\\\" \\\\\"", "a \"b\" \\");
    check_file("write t \"\"", "");
    check_file("write t \"1234567890123456789012345678901234567890123456789012345678901234567890\"",
        "123456789012345678901234567890123456789012345678901234567890123");
    check_file("write t \"open", NULL);
    check_file("write t hello", NULL);
    check_file("write t \"a\" b", NULL);
    check_file("write o \"a\"", NULL);
    return failures == 0 ? 0 : 1;
}
