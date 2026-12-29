// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_SHADE_H
#define NODRAW_SHADE_H

#include "surface.h"

// Points from the art towards the light. z points towards the viewer.
typedef struct {
    double x, y, z;
} Light;

// Returns a brightness step, from 0 (darkest) to steps - 1 (brightest).
int shade_step(Surface surface, const Shape *shape, Point point, Light light, int steps);

#endif
