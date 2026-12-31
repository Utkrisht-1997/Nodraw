// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PAINTING_H
#define NODRAW_PAINTING_H

#include "image.h"
#include "point.h"

#include <stdbool.h>

#define PAINTING_MAX_SIZE 512

// Single pixels that somebody painted. It is only as large as it has to be. Left and top say where its corner is,
// seen from the middle.
typedef struct {
    int left, top, width, height;
    Color *pixels; // Either transparent or not, but nothing in between.
    double *depths; // How far the middle of each pixel is from the edge, or NULL if nobody has asked yet.
} Painting;

// Every painting has a number, and stays until the program ends. So a node only needs the number, and undo can go back
// to an older one. Number 0 is empty, and so is a number that doesn't exist.
const Painting *painting_get(int number);

// Returns the number, or -1 if it is too large or memory runs out. The same painting always gets the same number.
int painting_add(int left, int top, int width, int height, const Color *pixels);

// Returns a new number for the same painting, only to change it with painting_draw. Returns -1 if memory runs out.
int painting_copy(int number);

// Changes one pixel. A transparent color takes it away. Never use this if somebody else may have the number.
bool painting_draw(int number, int x, int y, Color color);

// Gives a pixel this color, and all around it that have the same one. Goes from left and top up to but without right
// and bottom. Returns the number of the new painting, or -1 if it is too large or memory runs out.
int painting_fill(int number, int x, int y, Color color, int left, int top, int right, int bottom);

// Transparent if there is nothing.
Color painting_color(const Painting *painting, int x, int y);
bool painting_contains(const Painting *painting, Point point);

// About how far the edge is from a point inside. Its steps are smooth.
double painting_depth(const Painting *painting, Point point);
// The largest of them. For a big painting, that would take too long, so it is only half of its narrow side.
double painting_deepest(const Painting *painting);

#endif
