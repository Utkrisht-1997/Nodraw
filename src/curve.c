// SPDX-License-Identifier: GPL-3.0-or-later
#include "curve.h"

#include <math.h>
#include <string.h>

#define CAP_POINTS 5

static Point subtract(Point a, Point b)
{
    return (Point){a.x - b.x, a.y - b.y};
}

// Makes it this long. Without a direction, it stays (0, 0).
static Point stretch(Point way, double length)
{
    const double old = hypot(way.x, way.y);
    return old > 0 ? (Point){way.x / old * length, way.y / old * length} : (Point){0, 0};
}

// Where the curve goes at a point, on the side towards the next one (step 1) or the one before (step -1).
static Point find_way(const Node *node, int index, int step, bool closed)
{
    const int count = node->point_count;
    const Point here = node->points[index].place;
    const Point next = node->points[(index + step + count) % count].place;
    const bool end = !closed && (index == 0 || index == count - 1);
    const Point before = end || node->points[index].corner ? here : node->points[(index - step + count) % count].place;
    return subtract(next, before);
}

// A Bezier curve from one point to the next. Along goes from 0 to 1.
static Point find_place(const Node *node, int index, double along, bool closed)
{
    const int next = (index + 1) % node->point_count;
    const Point from = node->points[index].place, to = node->points[next].place;
    // With this length, four points in a square are almost a circle.
    const double length = hypot(to.x - from.x, to.y - from.y) * 0.39 * node->settings[1] / 100;
    const Point out = stretch(find_way(node, index, 1, closed), length);
    const Point in = stretch(find_way(node, next, -1, closed), length);
    const Point points[4] = {from, {from.x + out.x, from.y + out.y}, {to.x + in.x, to.y + in.y}, to};
    const double back = 1 - along;
    const double parts[4] = {back * back * back, 3 * back * back * along, 3 * back * along * along,
        along * along * along};
    Point place = {0, 0};
    for (int i = 0; i < 4; i++) {
        place = point_move(place, points[i].x * parts[i], points[i].y * parts[i]);
    }
    return place;
}

// Fills places with points along the curve, at most max. Returns how many there are.
static int find_places(const Node *node, bool closed, Point *places, int max)
{
    const int pieces = node->point_count - !closed, steps = (int)fmin(16, (max - 1) / pieces);
    int count = 0;
    for (int i = 0; i < pieces * steps; i++) {
        places[count++] = find_place(node, i / steps, (double)(i % steps) / steps, closed);
    }
    if (!closed) {
        places[count++] = node->points[node->point_count - 1].place;
    }
    return count;
}

// Which way is to the side of the line. It is longer at a corner, so that the line keeps its width there.
static Point find_side(const Point *places, int count, int index)
{
    const Point here = places[index];
    Point in = stretch(subtract(here, places[index > 0 ? index - 1 : 0]), 1);
    Point out = stretch(subtract(places[index < count - 1 ? index + 1 : index], here), 1);
    in = in.x == 0 && in.y == 0 ? out : in;
    out = out.x == 0 && out.y == 0 ? in : out;
    const Point way = stretch((Point){in.x + out.x, in.y + out.y}, 1);
    const double turn = way.x * in.x + way.y * in.y;
    return stretch((Point){way.y, -way.x}, 1 / fmax(turn, 0.5));
}

// Goes along one side of the line, around its end and back on the other side.
static Shape make_line(const Node *node)
{
    const bool round = node->settings[0] == 0;
    Point places[SHAPE_MAX_POINTS];
    const int count = find_places(node, false, places, SHAPE_MAX_POINTS / 2 - CAP_POINTS);
    double length = 0;
    for (int i = 1; i < count; i++) {
        length += hypot(places[i].x - places[i - 1].x, places[i].y - places[i - 1].y);
    }
    Shape shape = {0};
    double done = 0;
    for (int i = 0; i < 2 * count; i++) {
        const int index = i < count ? i : 2 * count - 1 - i, turn = i < count ? 1 : -1;
        const int before = index - (turn > 0 ? 1 : -1);
        if (i > 0 && i != count) {
            done += turn * hypot(places[index].x - places[before].x, places[index].y - places[before].y);
        }
        const double along = length > 0 ? done / length : 0;
        const double radius = (node->settings[3] * (1 - along) + node->settings[4] * along) / 2;
        const Point side = find_side(places, count, index);
        const Point edge = {side.x * radius * turn, side.y * radius * turn};
        shape_add(&shape, point_move(places[index], edge.x, edge.y));
        for (int j = 1; round && (i == count - 1 || i == 2 * count - 1) && j <= CAP_POINTS; j++) {
            const Point cap = point_rotate(edge, (Point){0, 0}, 180.0 * j / (CAP_POINTS + 1));
            shape_add(&shape, point_move(places[index], cap.x, cap.y));
        }
    }
    return shape;
}

Part curve_part(const Node *node)
{
    const bool filled = node->settings[0] == 2;
    const SurfaceKind surface = node->settings[5] == SHAPE_FLAT ? SURFACE_FLAT : SURFACE_ROUND;
    Part part = {.surface = {surface, fmax(node->settings[3], node->settings[4]) / 2},
        .material = MATERIAL_STEEL, .exact = true};
    if (filled) {
        part.shape.count = find_places(node, true, part.shape.points, SHAPE_MAX_POINTS);
        Point low = {INFINITY, INFINITY}, high = {-INFINITY, -INFINITY};
        for (int i = 0; i < part.shape.count; i++) {
            const Point point = part.shape.points[i];
            low = (Point){fmin(low.x, point.x), fmin(low.y, point.y)};
            high = (Point){fmax(high.x, point.x), fmax(high.y, point.y)};
        }
        part.surface.size = fmin(high.x - low.x, high.y - low.y) / 2;
    } else {
        part.shape = make_line(node);
    }
    // Slightly off, so that pixels exactly on an edge belong to it on one side only.
    part.shape = shape_move(part.shape, 0.0000001, 0.0000001);
    const double thickness = node->settings[2];
    if (thickness > 0 && thickness < part.surface.size) {
        part.shape.thickness = thickness;
        part.surface.size = thickness / 2;
    }
    return part;
}

// How far this place is from a straight line between two points. Along says where: 0 or less at the first point, and 1
// or more at the second.
static double measure(Point from, Point to, Point place, double *along)
{
    const Point way = subtract(to, from), here = subtract(place, from);
    const double square = way.x * way.x + way.y * way.y;
    *along = square > 0 ? (here.x * way.x + here.y * way.y) / square : 0;
    const double part = fmin(fmax(*along, 0), 1);
    return hypot(here.x - way.x * part, here.y - way.y * part);
}

bool curve_add(Node *node, Point place)
{
    const int count = node->point_count;
    if (count >= NODE_MAX_POINTS) {
        return false;
    }
    const bool closed = node->settings[0] == 2;
    int index = count;
    double nearest = INFINITY;
    for (int i = 0; i < count - !closed; i++) {
        double along;
        const double distance = measure(node->points[i].place, node->points[(i + 1) % count].place, place, &along);
        if (distance < nearest) {
            nearest = distance;
            const bool before = !closed && i == 0 && along <= 0, after = !closed && i == count - 2 && along >= 1;
            index = before ? 0 : after ? count : i + 1;
        }
    }
    memmove(&node->points[index + 1], &node->points[index], (size_t)(count - index) * sizeof(CurvePoint));
    node->points[index] = (CurvePoint){place, false};
    node->point_count++;
    // The keys stay with their points.
    for (int i = 0; i < node->key_count; i++) {
        node->keys[i].setting = (short)(node->keys[i].setting + (node->keys[i].setting >= KEY_POINT + index));
    }
    return true;
}

bool curve_remove(Node *node, int index)
{
    if (node->point_count <= 2) {
        return false;
    }
    node->point_count--;
    memmove(&node->points[index], &node->points[index + 1], (size_t)(node->point_count - index) * sizeof(CurvePoint));
    int left = 0;
    for (int i = 0; i < node->key_count; i++) {
        Key key = node->keys[i];
        if (key.setting != KEY_POINT + index) {
            key.setting = (short)(key.setting - (key.setting > KEY_POINT + index));
            node->keys[left++] = key;
        }
    }
    node->key_count = left;
    return true;
}
