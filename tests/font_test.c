// SPDX-License-Identifier: GPL-3.0-or-later
#include "font.h"
#include "read.h"
#include "run.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static Graph graph;
static Font font;

static bool make_font(const char *text, Image *image)
{
    ReadError error;
    return graph_read(&graph, text, 0, &error) && font_draw(&graph, graph_output(&graph), image, &font);
}

// Puts a text together as a game does, and compares it with the one that Nodraw draws.
static bool is_same_text(const Image *image, const char *text)
{
    Image drawn;
    if (!graph_run(&graph, graph_output(&graph), &drawn)) {
        return false;
    }
    int width = 0;
    for (const char *next = text; *next != '\0'; next++) {
        width += font.letters[*next - LETTER_FIRST].advance;
    }
    const int spacing = (int)graph.nodes[0].settings[2], size = (int)graph.nodes[0].settings[1];
    int right = drawn.width / 2 - (width - spacing) / 2, wrong = 0, filled = 0;
    const int down = drawn.height / 2 - 7 * size / 2;
    for (const char *next = text; *next != '\0'; next++) {
        const FontLetter *letter = &font.letters[*next - LETTER_FIRST];
        for (int i = 0; i < letter->width * letter->height; i++) {
            const int x = i % letter->width, y = i / letter->width;
            const Color color = image_get(image, letter->x + x, letter->y + y);
            const Color other = image_get(&drawn, right + letter->right + x, down + letter->down + y);
            filled += color.a > 0;
            wrong += color.a > 0 && memcmp(&color, &other, sizeof(Color)) != 0;
        }
        right += letter->advance;
    }
    image_free(&drawn);
    return wrong == 0 && filled > 0;
}

int main(void)
{
    Image image;
    check(make_font("t = Text size 2 spacing 3\nwrite t \"Why, Jo?\"\nl = Outline t\n"
        "o = Output l width 160 height 40\n", &image), "a font can be made");
    check(is_same_text(&image, "Why, Jo?"), "its letters make the same text as Nodraw");
    check(font.letters[0].width == 0 && font.letters[0].advance == 9, "a space is empty, but has a width");
    bool apart = true;
    for (int i = 0; i < FONT_LETTERS * FONT_LETTERS; i++) {
        const FontLetter *a = &font.letters[i % FONT_LETTERS], *b = &font.letters[i / FONT_LETTERS];
        apart = apart && (a >= b || a->width == 0 || b->width == 0 || a->x + a->width < b->x || b->x + b->width < a->x
            || a->y + a->height < b->y || b->y + b->height < a->y);
    }
    check(apart, "no letters touch each other in the picture");
    static char text[16384];
    const int length = font_write(&font, &image, "gold.png", text, sizeof(text));
    check(length == (int)strlen(text) && strstr(text, "file=\"gold.png\"\nchars count=95\n") != NULL
            && strstr(text, "char id=126 ") != NULL, "all letters are in the file");
    const char *base = strstr(text, "base=");
    const int above = base == NULL ? 0 : atoi(base + 5) - font.base;
    check(abs(2 * above - (font.line - font.base)) <= 1, "large letters are in the middle of their line");
    check(font_write(&font, &image, "gold.png", text, 50) == length, "it says how much room it needs");
    image_free(&image);
    check(!make_font("r = Rectangle\no = Output r\n", &image), "without a Text, there is no font");
    return failures == 0 ? 0 : 1;
}
