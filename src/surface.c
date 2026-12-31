// SPDX-License-Identifier: GPL-3.0-or-later
#include "surface.h"

#include <math.h>
#include <stddef.h>

// Straight lines from point to point, so that a flat part stays flat. Along goes from 0 to 1.
static double curve_height(const double heights[SURFACE_POINTS], double along)
{
    const double place = along * (SURFACE_POINTS - 1);
    // The last point has no line after it.
    const int i = (int)fmin(place, SURFACE_POINTS - 2);
    return heights[i] + (heights[i + 1] - heights[i]) * (place - i);
}

double surface_rise(Surface surface, double depth)
{
    const double limited = fmin(depth, surface.size);
    switch (surface.kind) {
    case SURFACE_FLAT: return 0;
    // Without any edge, because every side continues into another part, there is nothing to rise from.
    case SURFACE_RIDGE: return isinf(depth) ? 0 : depth;
    case SURFACE_ROUND: return sqrt(limited * (2 * surface.size - limited));
    case SURFACE_BEVEL: return limited;
    case SURFACE_OWN:
        return surface.size > 0 ? surface.size * curve_height(surface.heights, limited / surface.size) : 0;
    }
    return 0;
}

double surface_height(Surface surface, const Shape *shape, Point point)
{
    if (!shape_contains(shape, point)) {
        return 0;
    }

    double depth = shape_distance(shape, point, false);
    for (const Hole *hole = surface.holes; hole != NULL; hole = hole->next) {
        depth = fmin(depth, shape_distance(hole->shape, point, true));
    }
    double height = surface_rise(surface, depth);
    if (surface.bumps.amount > 0) {
        // Large bumps are higher, so that they are as steep as small ones.
        height += surface.bumps.amount * fmin(surface.bumps.width, surface.bumps.height)
            * noise_at(&surface.bumps, shape_grain(shape, point));
    }
    return height;
}
