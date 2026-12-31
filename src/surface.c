// SPDX-License-Identifier: GPL-3.0-or-later
#include "surface.h"

#include <math.h>
#include <stddef.h>

static double distance_to_side(Point a, Point b, Point point)
{
    const double side_x = b.x - a.x;
    const double side_y = b.y - a.y;
    const double length_squared = side_x * side_x + side_y * side_y;

    // How far along the side the nearest spot is: 0 at a, 1 at b.
    double along = 0;
    if (length_squared > 0) {
        along = ((point.x - a.x) * side_x + (point.y - a.y) * side_y) / length_squared;
        along = fmax(0, fmin(1, along));
    }
    return hypot(point.x - (a.x + along * side_x), point.y - (a.y + along * side_y));
}

static double distance_to_edge(const Shape *shape, Point point, bool whole)
{
    double nearest = INFINITY;
    for (int i = 0; i < shape->count; i++) {
        // The surface continues into the next part, so this is not a real edge. A hole has only real ones.
        if (shape->joined[i] && !whole) {
            continue;
        }
        const Point a = shape->points[i];
        const Point b = shape->points[(i + 1) % shape->count];
        nearest = fmin(nearest, distance_to_side(a, b, point));
    }
    return nearest;
}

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

    double depth = distance_to_edge(shape, point, false);
    for (const Hole *hole = surface.holes; hole != NULL; hole = hole->next) {
        depth = fmin(depth, distance_to_edge(hole->shape, point, true));
    }
    return surface_rise(surface, depth);
}
