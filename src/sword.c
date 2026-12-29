// SPDX-License-Identifier: GPL-3.0-or-later
#include "sword.h"

#include <math.h>

static Shape rectangle(double width, double height)
{
    const double half = width / 2;
    return (Shape){{{-half, 0}, {half, 0}, {half, height}, {-half, height}}, 4};
}

Shape blade_shape(Blade blade)
{
    // A tip longer than the blade would turn the outline inside out.
    const double tip_end = fmin(blade.tip_length, blade.length);
    const double base = blade.width / 2;
    const double shoulder = base * (1 - blade.taper);
    Shape shape = {{
        {0, 0},
        {shoulder, tip_end}, {base, blade.length},
        {-base, blade.length}, {-shoulder, tip_end},
    }, 5};
    shape.joined[2] = true;
    return shape;
}

Shape guard_shape(Guard guard)
{
    return rectangle(guard.width, guard.thickness);
}

Shape handle_shape(Handle handle)
{
    Shape shape = rectangle(handle.width, handle.length);
    shape.joined[0] = true;
    shape.joined[2] = true;
    return shape;
}

Shape pommel_shape(Pommel pommel)
{
    // At this size, 24 straight sides can't be told apart from a circle.
    const int sides = 24;
    const Point center = {0, pommel.size / 2};
    Shape circle = {0};
    for (int i = 0; i < sides; i++) {
        shape_add(&circle, point_rotate((Point){0, 0}, center, 360.0 * i / sides));
    }
    return circle;
}

Part blade_part(Blade blade)
{
    return (Part){blade_shape(blade), {SURFACE_RIDGE, 0}, MATERIAL_STEEL};
}

Part guard_part(Guard guard)
{
    return (Part){guard_shape(guard), {SURFACE_BEVEL, 1}, MATERIAL_GOLD};
}

Part handle_part(Handle handle)
{
    return (Part){handle_shape(handle), {SURFACE_ROUND, handle.width / 2}, MATERIAL_LEATHER};
}

Part pommel_part(Pommel pommel)
{
    return (Part){pommel_shape(pommel), {SURFACE_ROUND, pommel.size / 2}, MATERIAL_GOLD};
}

static double left_end(const Shape *shape)
{
    double left = 0;
    for (int i = 0; i < shape->count; i++) {
        left = fmin(left, shape->points[i].x);
    }
    return left;
}

static double bottom_end(const Shape *shape)
{
    double bottom = 0;
    for (int i = 0; i < shape->count; i++) {
        bottom = fmax(bottom, shape->points[i].y);
    }
    return bottom;
}

// How far below its highest point the shape begins at this x.
static double top_at(const Shape *shape, double x)
{
    double top = bottom_end(shape);
    for (int i = 0; i < shape->count; i++) {
        const Point a = shape->points[i];
        const Point b = shape->points[(i + 1) % shape->count];
        if ((a.x <= x) != (b.x <= x)) {
            top = fmin(top, a.y + (x - a.x) * (b.y - a.y) / (b.x - a.x));
        }
    }
    return top;
}

void sword_assemble(Part parts[SWORD_PARTS])
{
    double tops[SWORD_PARTS] = {0};
    int last = 0;
    for (int i = 1; i < SWORD_PARTS; i++) {
        const Shape *above = &parts[last].shape;
        const Shape *below = &parts[i].shape;
        if (above->count == 0) {
            last = i;
        }
        if (above->count == 0 || below->count == 0) {
            continue;
        }
        // A round part moves up until it covers the corners of the part above.
        const double corner = fmax(left_end(above), left_end(below));
        tops[i] = tops[last] + bottom_end(above) - top_at(below, corner);
        last = i;
    }

    const double total = tops[last] + bottom_end(&parts[last].shape);
    for (int i = 0; i < SWORD_PARTS; i++) {
        parts[i].shape = shape_move(parts[i].shape, 0, tops[i] - total / 2);
    }
}

void sword_parts(Sword sword, Part parts[SWORD_PARTS])
{
    parts[0] = blade_part(sword.blade);
    parts[1] = guard_part(sword.guard);
    parts[2] = handle_part(sword.handle);
    parts[3] = pommel_part(sword.pommel);
    sword_assemble(parts);
}

void sword_shapes(Sword sword, Shape shapes[SWORD_PARTS])
{
    Part parts[SWORD_PARTS];
    sword_parts(sword, parts);
    for (int i = 0; i < SWORD_PARTS; i++) {
        shapes[i] = parts[i].shape;
    }
}

static Point middle_of(const Shape *shape)
{
    Point middle = {0, 0};
    for (int i = 0; i < shape->count; i++) {
        middle.x += shape->points[i].x / shape->count;
        middle.y += shape->points[i].y / shape->count;
    }
    return middle;
}

// The move that puts a point on the nearest middle or corner of a pixel.
static Point to_pixel(Point point, bool corner)
{
    const double half = corner ? 0 : 0.5;
    // Slightly off, so no edge runs exactly through the middle of other pixels.
    const double nudge = 0.0001;
    const double x = floor(point.x + 0.5 - half) + half + nudge;
    const double y = floor(point.y + 0.5 - half) + half + nudge;
    return (Point){x - point.x, y - point.y};
}

// A circle 6 pixels wide has its middle between two pixels, not on one.
static bool has_even_size(const Shape *shape)
{
    const Point middle = middle_of(shape);
    double radius = 0;
    for (int i = 0; i < shape->count; i++) {
        radius = fmax(radius, hypot(shape->points[i].x - middle.x, shape->points[i].y - middle.y));
    }
    return lround(radius * 2) % 2 == 0;
}

void sword_place(Part parts[SWORD_PARTS], Point center, double degrees)
{
    for (int i = 0; i < SWORD_PARTS; i++) {
        const Shape turned = shape_rotate(parts[i].shape, (Point){0, 0}, degrees);
        parts[i].shape = shape_move(turned, center.x, center.y);
    }

    // The whole sword follows the guard, so no gaps can open around it. Without a
    // guard, it follows the first part there is.
    int leader = parts[1].shape.count > 0 ? 1 : 0;
    while (leader < SWORD_PARTS - 1 && parts[leader].shape.count == 0) {
        leader++;
    }
    const Point move = to_pixel(middle_of(&parts[leader].shape), false);
    for (int i = 0; i < SWORD_PARTS; i++) {
        parts[i].shape = shape_move(parts[i].shape, move.x, move.y);
    }
    const Shape *pommel = &parts[3].shape;
    const Point pommel_move = to_pixel(middle_of(pommel), has_even_size(pommel));
    parts[3].shape = shape_move(parts[3].shape, pommel_move.x, pommel_move.y);
}
