// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_VIEW_H
#define NODRAW_VIEW_H

// Where the picture is in the window. One picture pixel is zoom pixels wide.
typedef struct {
    int left, top;
    double zoom;
} View;

// Puts the picture in the middle, as large as fits with some room around it.
// Zoom is a whole number, so that all pixels get the same size. A picture that is too large is made 2, 3 or more
// times smaller.
View view_fit(int window_width, int window_height, int picture_width, int picture_height);

// Makes the picture larger, or smaller with a negative direction. The point under the mouse stays where it is.
View view_zoom(View view, double mouse_x, double mouse_y, int direction);

// Moves the picture back if it is so far outside that it would be lost.
View view_keep_inside(View view, int window_width, int window_height, int picture_width, int picture_height);

// Which part of the node drawing is visible. (left, top) is the point in the
// corner of the window. With a zoom of 2, everything has twice its normal size.
typedef struct {
    double left, top, zoom;
} Camera;

// Shows a whole area in the middle of the window, but never larger than normal.
Camera camera_fit(double left, double top, double width, double height, double window_width, double window_height);

// Zooms while the point under the mouse stays where it is.
Camera camera_zoom(Camera camera, double mouse_x, double mouse_y, double factor);

#endif
