// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SURFACE_H
#define NODRAW_SURFACE_H

#include "shape.h"

typedef enum {
    SURFACE_FLAT,
    SURFACE_RIDGE, // Rises evenly to the middle, like a roof.
    SURFACE_ROUND, // Curves up, like a ball or a tube.
    SURFACE_BEVEL, // Slanted edges around a flat top.
} SurfaceKind;

// Size is how far from the edge a round or bevel surface stops rising.
typedef struct {
    SurfaceKind kind;
    double size;
} Surface;

// How far the surface rises towards the viewer, in pixels. Outside it is 0.
double surface_height(Surface surface, const Shape *shape, Point point);

#endif
