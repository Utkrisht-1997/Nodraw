// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_POINT_H
#define NODRAW_POINT_H

// An exact position. Pixel (3, 2) covers x from 3 to 4 and y from 2 to 3.
typedef struct {
    double x, y;
} Point;

Point point_move(Point point, double right, double down);

// Turns clockwise on screen, because y grows downwards.
Point point_rotate(Point point, Point center, double degrees);

#endif
