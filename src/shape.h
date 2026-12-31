// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SHAPE_H
#define NODRAW_SHAPE_H

#include "noise.h"
#include "painting.h"
#include "point.h"

#include <stdbool.h>

#define SHAPE_MAX_POINTS 128

// Points that go everywhere with a shape, but aren't drawn.
enum {
    MARK_FROM, // The line of an axis, or a point if both are the same. Only used if the shape is marked.
    MARK_TO,
    MARK_DOWN, // Only used by a curve.
    GRAIN, // Where noise begins, and one pixel to the right and down from there. All the same without noise.
    GRAIN_RIGHT,
    GRAIN_DOWN,
    GUIDE_COUNT,
};

// Corners in order around the outline. The last one connects back to the first.
typedef struct {
    Point points[SHAPE_MAX_POINTS];
    int count;
    // Marks sides that touch another part. Side 0 goes from corner 0 to corner 1.
    bool joined[SHAPE_MAX_POINTS];
    // If it isn't 0, only this much is left along the outline, and the rest is empty.
    double thickness;
    Noise rough; // Takes this away from the edges, but not from joined sides.
    Point guides[GUIDE_COUNT];
    bool marked;
    const Painting *painting; // If it isn't NULL, only its pixels are left. They go with the noise.
} Shape;

// Returns false if the shape is full.
bool shape_add(Shape *shape, Point point);

bool shape_contains(const Shape *shape, Point point);

// How far the nearest edge is. The surface continues over a joined side, so that one only counts if all of them do.
double shape_distance(const Shape *shape, Point point, bool all);

// Starts noise here, unless the shape already has some.
void shape_start_grain(Shape *shape);

// Where this point was when the noise started, so that noise turns and grows with the shape.
Point shape_grain(const Shape *shape, Point point);

// These return a changed copy.
Shape shape_move(Shape shape, double right, double down);
Shape shape_rotate(Shape shape, Point center, double degrees);

#endif
