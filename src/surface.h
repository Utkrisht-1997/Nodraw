// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SURFACE_H
#define NODRAW_SURFACE_H

#include "shape.h"

typedef enum {
    SURFACE_FLAT,
    SURFACE_RIDGE, // Rises evenly to the middle, like a roof.
    SURFACE_ROUND, // Curves up, like a ball or a tube.
    SURFACE_BEVEL, // Slanted edges around a flat top.
    SURFACE_OWN,   // Follows a curve that the user chooses.
} SurfaceKind;

#define SURFACE_POINTS 4

// Size is how far from the edge a surface stops changing. Flat and ridge don't have it.
typedef struct {
    SurfaceKind kind;
    double size;
    // Only for a surface of your own: evenly from the edge to size, where 1 is as high as size.
    double heights[SURFACE_POINTS];
} Surface;

// How far the surface rises towards the viewer, in pixels. Outside it is 0.
double surface_height(Surface surface, const Shape *shape, Point point);

#endif
