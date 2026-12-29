// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape.h"

bool shape_add(Shape *shape, Point point)
{
    if (shape->count >= SHAPE_MAX_POINTS) {
        return false;
    }
    shape->points[shape->count] = point;
    shape->count++;
    return true;
}

// Walking right from a point inside, you cross the outline an odd number of times.
bool shape_contains(const Shape *shape, Point point)
{
    bool inside = false;
    for (int i = 0; i < shape->count; i++) {
        const Point a = shape->points[i];
        const Point b = shape->points[(i + 1) % shape->count];

        const bool reaches_this_height = (a.y > point.y) != (b.y > point.y);
        if (!reaches_this_height) {
            continue;
        }
        const double crossing_x = a.x + (point.y - a.y) * (b.x - a.x) / (b.y - a.y);
        if (crossing_x > point.x) {
            inside = !inside;
        }
    }
    return inside;
}

Shape shape_move(Shape shape, double right, double down)
{
    for (int i = 0; i < shape.count; i++) {
        shape.points[i] = point_move(shape.points[i], right, down);
    }
    return shape;
}

Shape shape_rotate(Shape shape, Point center, double degrees)
{
    for (int i = 0; i < shape.count; i++) {
        shape.points[i] = point_rotate(shape.points[i], center, degrees);
    }
    return shape;
}
