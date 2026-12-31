// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_FONT_H
#define NODRAW_FONT_H

#include "graph.h"
#include "image.h"
#include "letters.h"

#include <stddef.h>

#define FONT_LETTERS (LETTER_LAST - LETTER_FIRST + 1)

// Where the drawing of a letter is in the picture, and where it belongs in a line of text.
typedef struct {
    int x, y, width, height;
    int right, down; // From where the writing is. An outline begins before that, for example.
    int advance;     // From there to the next letter.
} FontLetter;

typedef struct {
    FontLetter letters[FONT_LETTERS];
    int line, base; // How far the next line is, and how far down the letters stand.
} Font;

// Makes a picture with every letter, in the look of this graph. All of its Text nodes get the same letter. Returns
// false if there is none, or memory runs out. The caller must free the image with image_free.
bool font_draw(const Graph *graph, int result, Image *image, Font *font);

// Writes a .fnt file, which Godot and many other programs know. Picture is the name of its file. Returns the length,
// which is size or more if there was not enough room.
int font_write(const Font *font, const Image *image, const char *picture, char *text, size_t size);

#endif
