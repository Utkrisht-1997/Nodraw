// SPDX-License-Identifier: GPL-3.0-or-later
#include "surface.h"

#include <math.h>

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

static double distance_to_edge(const Shape *shape, Point point)
{
    double nearest = INFINITY;
    for (int i = 0; i < shape->count; i++) {
        // The surface continues into the next part, so this is not a real edge.
        if (shape->joined[i]) {
            continue;
        }
        const Point a = shape->points[i];
        const Point b = shape->points[(i + 1) % shape->count];
        nearest = fmin(nearest, distance_to_side(a, b, point));
    }
    return nearest;
}

double surface_height(Surface surface, const Shape *shape, Point point)
{
    if (!shape_contains(shape, point)) {
        return 0;
    }

    const double depth = distance_to_edge(shape, point);
    const double limited = fmin(depth, surface.size);
    switch (surface.kind) {
    case SURFACE_FLAT: return 0;
    case SURFACE_RIDGE: return depth;
    case SURFACE_ROUND: return sqrt(limited * (2 * surface.size - limited));
    case SURFACE_BEVEL: return limited;
    }
    return 0;
}
