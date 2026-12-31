// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PANEL_H
#define NODRAW_PANEL_H

#include "sheet.h"

// Part of a picture that can get any size. Its four corners stay as they are, and what is between them is stretched.
typedef struct {
    int left, top, width, height; // Without the empty space around it. All 0 if there is nothing at all.
    // How much isn't stretched on each side.
    int margin_left, margin_top, margin_right, margin_bottom;
} Panel;

// Finds the largest part around the middle where every column, or every row, is the same. If there are several states
// in the sheet, that is for all of them together. Width and height are the size of one.
Panel panel_find(const Image *image, Sheet sheet, int states, int width, int height);

// Writes a file for Godot 4: a StyleBoxTexture for one state, or a Theme for buttons for several. Picture is its file
// name. Returns the length, which is size or more if there was not enough room.
int panel_write(Panel panel, Sheet sheet, int states, int width, int height, const char *picture, char *text,
    size_t size);

#endif
