// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_POINT_H
#define NODRAW_POINT_H

// An exact position. Pixel (3, 2) covers x from 3 to 4 and y from 2 to 3.
typedef struct {
    double x, y;
} Point;

// Goes through both points, without an end. If they are the same, it is only a point.
typedef struct {
    Point from, to;
    Point down; // Only for a curve. Then these are its middle, and one pixel to the right and down from there.
} Line;

Point point_move(Point point, double right, double down);

// Turns clockwise on screen, because y grows downwards.
Point point_rotate(Point point, Point center, double degrees);

#endif
