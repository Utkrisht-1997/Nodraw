// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SURFACE_H
#define NODRAW_SURFACE_H

#include "noise.h"
#include "shape.h"

typedef enum {
    SURFACE_FLAT,
    SURFACE_RIDGE, // Rises evenly to the middle, like a roof.
    SURFACE_ROUND, // Curves up, like a ball or a tube.
    SURFACE_BEVEL, // Slanted edges around a flat top.
    SURFACE_OWN,   // Follows a curve that the user chooses.
} SurfaceKind;

#define SURFACE_POINTS 4

// A list of shapes that are cut out. Their edges count like the edge of the shape itself.
typedef struct Hole {
    const Shape *shape;
    const struct Hole *next;
} Hole;

// An ellipse around several shapes, which rises like their surface. Share is how much of the light follows it
// instead of the shape itself, 0 to 1.
typedef struct {
    Point middle;
    double width, height;
    double share;
    double size; // Like that of the surface, but 1 reaches the middle.
} Dome;

// Size is how far from the edge a surface stops changing. Flat and ridge don't have it.
typedef struct {
    SurfaceKind kind;
    double size;
    // Only for a surface of your own: evenly from the edge to size, where 1 is as high as size.
    double heights[SURFACE_POINTS];
    const Hole *holes; // NULL if there are none. Never freed.
    Dome dome;         // Doesn't change the height.
    Noise bumps;
} Surface;

// The same at a distance from the edge, for any shape.
double surface_rise(Surface surface, double depth);

// How far the surface rises towards the viewer, in pixels. Outside the shape it is 0.
// A point inside a hole must not be asked for.
double surface_height(Surface surface, const Shape *shape, Point point);

#endif
