// SPDX-License-Identifier: GPL-3.0-or-later
#include "bend.h"

#include <math.h>

// How many corners make the outside of a knee round.
#define ROUND_POINTS 5

static double find_depth(const Joint *joint, Point point)
{
    return (point.x - joint->point.x) * joint->away.x + (point.y - joint->point.y) * joint->away.y;
}

static Point turn(const Joint *joint, Point point, double share)
{
    return point_rotate(point, joint->point, joint->degrees * share);
}

bool joint_is_in(const Joint *joint, const Shape *shape)
{
    Shape full = *shape;
    full.thickness = 0;
    full.rough.amount = 0;
    return shape->count > 0 && shape_contains(&full, joint->point);
}

bool joint_moves(const Joint *joint, const Shape *shape)
{
    double least = INFINITY, most = -INFINITY;
    for (int i = 0; i < shape->count; i++) {
        const double depth = find_depth(joint, shape->points[i]);
        least = fmin(least, depth);
        most = fmax(most, depth);
    }
    return least + most > 0;
}

static bool is_crossed(const Joint *joint, Point a, Point b)
{
    return (find_depth(joint, a) > 0) != (find_depth(joint, b) > 0);
}

Shape joint_bend(const Joint *joint, const Shape *old)
{
    int crossings = 0;
    for (int i = 0; i < old->count; i++) {
        crossings += is_crossed(joint, old->points[i], old->points[(i + 1) % old->count]);
    }
    const int room = crossings > 0 ? (SHAPE_MAX_POINTS - old->count) / crossings : 0;
    const int extra = room < ROUND_POINTS ? room : ROUND_POINTS;

    Shape shape = *old;
    shape.count = 0;
    for (int i = 0; i < old->count; i++) {
        const Point a = old->points[i], b = old->points[(i + 1) % old->count];
        const double from = find_depth(joint, a), to = find_depth(joint, b);
        shape.joined[shape.count] = old->joined[i];
        shape_add(&shape, from > 0 ? turn(joint, a, 1) : a);
        for (int j = 0; j < extra && is_crossed(joint, a, b); j++) {
            const double part = from / (from - to), share = extra > 1 ? (double)j / (extra - 1) : 0.5;
            const Point middle = {a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part};
            shape.joined[shape.count] = old->joined[i];
            shape_add(&shape, turn(joint, middle, from > 0 ? 1 - share : share));
        }
    }
    // Noise and gradients can't bend, so they stay as they are. Marks go with their own side.
    for (int i = MARK_FROM; i <= MARK_DOWN; i++) {
        shape.guides[i] = find_depth(joint, old->guides[i]) > 0 ? turn(joint, old->guides[i], 1) : old->guides[i];
    }
    return shape;
}
