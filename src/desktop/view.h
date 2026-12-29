// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_VIEW_H
#define NODRAW_VIEW_H

// Where the picture is in the window. One picture pixel is zoom pixels wide.
typedef struct {
    int left, top, zoom;
} View;

// Puts the picture in the middle, as large as fits with some room around it.
// Zoom is always a whole number, so that all pixels get the same size.
View view_fit(int window_width, int window_height, int picture_width, int picture_height);

#endif
