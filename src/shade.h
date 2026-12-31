// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SHADE_H
#define NODRAW_SHADE_H

#include "surface.h"

// Points from the art towards the light, or away from a surface. z points towards the viewer.
typedef struct {
    double x, y, z;
} Light;

// The direction in which the surface faces at this point. Its length can be anything but 0.
Light shade_facing(Surface surface, const Shape *shape, Point point);

// Returns a brightness step, from 0 (darkest) to steps - 1 (brightest).
int shade_step(Surface surface, const Shape *shape, Point point, Light light, int steps);

#endif
