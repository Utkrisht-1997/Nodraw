// SPDX-License-Identifier: GPL-3.0-or-later
#include "font.h"

#include "run.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The width of the picture. A letter can only be wider if the letters are huge.
#define SHEET_WIDTH 256

static const Node *find_text(const Graph *graph)
{
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].kind == NODE_TEXT) {
            return &graph->nodes[i];
        }
    }
    return NULL;
}

static void write_letter(Graph *graph, char letter)
{
    for (int i = 0; i < graph->count; i++) {
        graph->nodes[i].text[0] = letter;
        graph->nodes[i].text[1] = '\0';
    }
}

// Finds what isn't empty.
static void find_drawing(const Image *image, FontLetter *letter)
{
    int left = image->width, top = image->height, right = -1, bottom = -1;
    for (int i = 0; i < image->width * image->height; i++) {
        const int x = i % image->width, y = i / image->width;
        if (image->pixels[i].a > 0) {
            left = x < left ? x : left;
            right = x > right ? x : right;
            top = y < top ? y : top;
            bottom = y;
        }
    }
    *letter = right < 0 ? (FontLetter){0} : (FontLetter){left, top, right - left + 1, bottom - top + 1, 0, 0, 0};
}

// Gives every letter a place in rows. Returns the size of the picture.
static void place_letters(Font *font, int *width, int *height)
{
    int x = 0, y = 0, row = 0;
    *width = SHEET_WIDTH;
    for (int i = 0; i < FONT_LETTERS; i++) {
        FontLetter *letter = &font->letters[i];
        if (x + letter->width > SHEET_WIDTH) {
            x = 0;
            y += row + 1;
            row = 0;
        }
        letter->x = x;
        letter->y = y;
        // An empty line in between, so that a neighbor never shows.
        x += letter->width + 1;
        row = letter->height > row ? letter->height : row;
        *width = letter->width > *width ? letter->width : *width;
    }
    *height = y + row;
}

static bool draw_letters(Graph *graph, int result, Image images[FONT_LETTERS], Font *font)
{
    const Node *text = find_text(graph);
    const double size = text->settings[1], spacing = text->settings[2];
    int highest = 0;
    for (int i = 0; i < FONT_LETTERS; i++) {
        const char letter = (char)(LETTER_FIRST + i);
        write_letter(graph, letter);
        if (!graph_run(graph, result, &images[i])) {
            return false;
        }
        const double width = letter_width(letter) * size;
        FontLetter *place = &font->letters[i];
        find_drawing(&images[i], place);
        // Text is in the middle of the picture. See run_text.
        place->right = place->x - (int)(images[i].width / 2 - floor(width / 2));
        place->down = place->y - (int)(images[i].height / 2 - floor((LETTER_HEIGHT - 2) * size / 2));
        place->advance = (int)(width + spacing);
        highest = place->height > highest ? place->height : highest;
    }
    font->base = (int)((LETTER_HEIGHT - 2) * size);
    font->line = (int)fmax(highest, LETTER_HEIGHT * size) + (int)size;
    return true;
}

bool font_draw(const Graph *graph, int result, Image *image, Font *font)
{
    Image images[FONT_LETTERS] = {0};
    *image = (Image){0};
    Graph *letters = malloc(sizeof(Graph));
    bool made = letters != NULL && find_text(graph) != NULL;
    if (made) {
        memcpy(letters, graph, sizeof(Graph));
        made = draw_letters(letters, result, images, font);
    }
    int from[FONT_LETTERS][2], width = 0, height = 0;
    for (int i = 0; made && i < FONT_LETTERS; i++) {
        from[i][0] = font->letters[i].x;
        from[i][1] = font->letters[i].y;
    }
    if (made) {
        place_letters(font, &width, &height);
        made = image_create(image, width, height);
    }
    for (int i = 0; made && i < FONT_LETTERS; i++) {
        const FontLetter *letter = &font->letters[i];
        for (int j = 0; j < letter->width * letter->height; j++) {
            const int x = j % letter->width, y = j / letter->width;
            image_set(image, letter->x + x, letter->y + y, image_get(&images[i], from[i][0] + x, from[i][1] + y));
        }
    }
    for (int i = 0; i < FONT_LETTERS; i++) {
        image_free(&images[i]);
    }
    free(letters);
    return made;
}

int font_write(const Font *font, const Image *image, const char *picture, char *text, size_t size)
{
    // As much room above a large letter as below it, so that a text is in the middle of a button.
    const int above = (font->line - font->base) / 2;
    int length = snprintf(text, size, "info face=\"%s\" size=%d bold=0 italic=0 unicode=1 stretchH=100 smooth=0 aa=1 "
        "padding=0,0,0,0 spacing=1,1\ncommon lineHeight=%d base=%d scaleW=%d scaleH=%d pages=1 packed=0\n"
        "page id=0 file=\"%s\"\nchars count=%d\n", picture, font->line, font->line, font->base + above, image->width,
        image->height, picture, FONT_LETTERS);
    for (int i = 0; i < FONT_LETTERS; i++) {
        const FontLetter *letter = &font->letters[i];
        const bool room = (size_t)length < size;
        length += snprintf(room ? text + length : NULL, room ? size - (size_t)length : 0,
            "char id=%d x=%d y=%d width=%d height=%d xoffset=%d yoffset=%d xadvance=%d page=0 chnl=15\n",
            LETTER_FIRST + i, letter->x, letter->y, letter->width, letter->height, letter->right, letter->down + above,
            letter->advance);
    }
    return length;
}
