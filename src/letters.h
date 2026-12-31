// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_LETTERS_H
#define NODRAW_LETTERS_H

#include "part.h"

// How high a line is, in pixels of a letter: 7 for a capital one, and 2 for the lower end of a g.
#define LETTER_HEIGHT 9
#define LETTER_FIRST ' '
#define LETTER_LAST '~'

// Letters that Nodraw doesn't know are shown as an empty box.
int letter_width(char letter);

bool letter_has_pixel(char letter, int x, int y);

// How many parts a letter needs. The i has two, for example.
#define LETTER_MAX_PARTS 6

// Makes the outlines of a letter, with its top left corner at (0, 0). Returns how many there are.
int letter_shapes(char letter, double size, Shape shapes[LETTER_MAX_PARTS]);

#endif
