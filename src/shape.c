// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape.h"

#include <math.h>
#include <stddef.h>

bool shape_add(Shape *shape, Point point)
{
    if (shape->count >= SHAPE_MAX_POINTS) {
        return false;
    }
    shape->points[shape->count] = point;
    shape->count++;
    return true;
}

// The square of the distance, because the root takes long and is only needed for the nearest side.
static double square_to_side(Point a, Point b, Point point)
{
    const double side_x = b.x - a.x, side_y = b.y - a.y;
    const double length_squared = side_x * side_x + side_y * side_y;

    // How far along the side the nearest spot is: 0 at a, 1 at b.
    double along = 0;
    if (length_squared > 0) {
        along = ((point.x - a.x) * side_x + (point.y - a.y) * side_y) / length_squared;
        along = along < 0 ? 0 : along > 1 ? 1 : along;
    }
    const double right = point.x - (a.x + along * side_x), down = point.y - (a.y + along * side_y);
    return right * right + down * down;
}

static double distance_to_outline(const Shape *shape, Point point, bool all)
{
    if (shape->painting != NULL) {
        const Point *guides = shape->guides;
        const double x = guides[GRAIN_RIGHT].x - guides[GRAIN].x, y = guides[GRAIN_RIGHT].y - guides[GRAIN].y;
        return painting_depth(shape->painting, shape_grain(shape, point)) * hypot(x, y);
    }
    double nearest = INFINITY;
    for (int i = 0; i < shape->count; i++) {
        if (all || !shape->joined[i]) {
            const Point next = shape->points[i + 1 < shape->count ? i + 1 : 0];
            const double square = square_to_side(shape->points[i], next, point);
            nearest = square < nearest ? square : nearest;
        }
    }
    return sqrt(nearest);
}

// Walking right from a point inside, you cross the outline once more often in one direction than in the other. So where
// a line crosses itself, there is no hole.
static bool is_inside_outline(const Shape *shape, Point point)
{
    int around = 0;
    for (int i = 0; i < shape->count; i++) {
        const Point a = shape->points[i];
        const Point b = shape->points[(i + 1) % shape->count];

        const bool reaches_this_height = (a.y > point.y) != (b.y > point.y);
        if (!reaches_this_height) {
            continue;
        }
        const double crossing_x = a.x + (point.y - a.y) * (b.x - a.x) / (b.y - a.y);
        if (crossing_x > point.x) {
            around += b.y > a.y ? 1 : -1;
        }
    }
    return around != 0 && (shape->painting == NULL || painting_contains(shape->painting, shape_grain(shape, point)));
}

bool shape_contains(const Shape *shape, Point point)
{
    if (!is_inside_outline(shape, point)
        || (shape->thickness > 0 && distance_to_outline(shape, point, true) > shape->thickness)) {
        return false;
    }
    const Noise *rough = &shape->rough;
    return rough->amount == 0 || distance_to_outline(shape, point, false)
        >= rough->amount * fmin(rough->width, rough->height) * noise_at(rough, shape_grain(shape, point));
}

double shape_distance(const Shape *shape, Point point, bool all)
{
    const double outer = distance_to_outline(shape, point, all);
    if (shape->thickness == 0 || !is_inside_outline(shape, point)) {
        return outer;
    }
    return fmin(outer, fabs(shape->thickness - distance_to_outline(shape, point, true)));
}

void shape_start_grain(Shape *shape)
{
    const Point *guides = shape->guides;
    if (guides[GRAIN].x == guides[GRAIN_RIGHT].x && guides[GRAIN].y == guides[GRAIN_RIGHT].y) {
        shape->guides[GRAIN] = (Point){0, 0};
        shape->guides[GRAIN_RIGHT] = (Point){1, 0};
        shape->guides[GRAIN_DOWN] = (Point){0, 1};
    }
}

Point shape_grain(const Shape *shape, Point point)
{
    const Point from = shape->guides[GRAIN], right = shape->guides[GRAIN_RIGHT], down = shape->guides[GRAIN_DOWN];
    const Point a = {right.x - from.x, right.y - from.y}, b = {down.x - from.x, down.y - from.y};
    const Point away = {point.x - from.x, point.y - from.y};
    const double area = a.x * b.y - a.y * b.x;
    // Seen exactly from the side, all of it is on one line.
    if (fabs(area) < 1e-6) {
        return away;
    }
    return (Point){(away.x * b.y - away.y * b.x) / area, (a.x * away.y - a.y * away.x) / area};
}

Shape shape_move(Shape shape, double right, double down)
{
    for (int i = 0; i < shape.count; i++) {
        shape.points[i] = point_move(shape.points[i], right, down);
    }
    for (int i = 0; i < GUIDE_COUNT; i++) {
        shape.guides[i] = point_move(shape.guides[i], right, down);
    }
    return shape;
}

Shape shape_rotate(Shape shape, Point center, double degrees)
{
    for (int i = 0; i < shape.count; i++) {
        shape.points[i] = point_rotate(shape.points[i], center, degrees);
    }
    for (int i = 0; i < GUIDE_COUNT; i++) {
        shape.guides[i] = point_rotate(shape.guides[i], center, degrees);
    }
    return shape;
}
