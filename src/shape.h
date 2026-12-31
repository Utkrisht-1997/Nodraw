// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SHAPE_H
#define NODRAW_SHAPE_H

#include "point.h"

#include <stdbool.h>

#define SHAPE_MAX_POINTS 64

// Corners in order around the outline. The last one connects back to the first.
typedef struct {
    Point points[SHAPE_MAX_POINTS];
    int count;
    // Marks sides that touch another part. Side 0 goes from corner 0 to corner 1.
    bool joined[SHAPE_MAX_POINTS];
    // If it isn't 0, only this much is left along the outline, and the rest is empty.
    double thickness;
    // A point that goes everywhere with the shape, but isn't drawn. Only used if it is marked.
    Point mark;
    bool marked;
} Shape;

// Returns false if the shape is full.
bool shape_add(Shape *shape, Point point);

bool shape_contains(const Shape *shape, Point point);

// How far the nearest edge is. The surface continues over a joined side, so that one only counts if all of them do.
double shape_distance(const Shape *shape, Point point, bool all);

// These return a changed copy.
Shape shape_move(Shape shape, double right, double down);
Shape shape_rotate(Shape shape, Point center, double degrees);

#endif
