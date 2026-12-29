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

// How far a round pommel must move up to cover the handle's corners.
static double pommel_overlap(Sword sword)
{
    const double radius = sword.pommel.size / 2;
    const double half_handle = fmin(sword.handle.width / 2, radius);
    return radius - sqrt(radius * radius - half_handle * half_handle);
}

void sword_shapes(Sword sword, Shape parts[SWORD_PARTS])
{
    parts[0] = blade_shape(sword.blade);
    parts[1] = guard_shape(sword.guard);
    parts[2] = handle_shape(sword.handle);
    parts[3] = pommel_shape(sword.pommel);

    const double lengths[SWORD_PARTS] = {
        sword.blade.length, sword.guard.thickness,
        sword.handle.length - pommel_overlap(sword), sword.pommel.size,
    };
    double total = 0;
    for (int i = 0; i < SWORD_PARTS; i++) {
        total += lengths[i];
    }

    // Each part starts where the one above it ends.
    double top = -total / 2;
    for (int i = 0; i < SWORD_PARTS; i++) {
        parts[i] = shape_move(parts[i], 0, top);
        top += lengths[i];
    }
}

void sword_parts(Sword sword, Part parts[SWORD_PARTS])
{
    Shape shapes[SWORD_PARTS];
    sword_shapes(sword, shapes);

    parts[0] = (Part){shapes[0], {SURFACE_RIDGE, 0}, MATERIAL_STEEL};
    parts[1] = (Part){shapes[1], {SURFACE_BEVEL, 1}, MATERIAL_GOLD};
    parts[2] = (Part){shapes[2], {SURFACE_ROUND, sword.handle.width / 2}, MATERIAL_LEATHER};
    parts[3] = (Part){shapes[3], {SURFACE_ROUND, sword.pommel.size / 2}, MATERIAL_GOLD};
}

// The move that puts the middle of a shape on the middle of a pixel.
static Point to_pixel_middle(const Shape *shape)
{
    Point middle = {0, 0};
    for (int i = 0; i < shape->count; i++) {
        middle.x += shape->points[i].x / shape->count;
        middle.y += shape->points[i].y / shape->count;
    }

    // Slightly off, so no edge runs exactly through the middle of other pixels.
    const double offset = 0.501;
    return (Point){floor(middle.x) + offset - middle.x, floor(middle.y) + offset - middle.y};
}

void sword_place(Part parts[SWORD_PARTS], Point center, double degrees)
{
    for (int i = 0; i < SWORD_PARTS; i++) {
        const Shape turned = shape_rotate(parts[i].shape, (Point){0, 0}, degrees);
        parts[i].shape = shape_move(turned, center.x, center.y);
    }

    // The whole sword follows the guard, so no gaps can open around it.
    const Point guard_move = to_pixel_middle(&parts[1].shape);
    for (int i = 0; i < SWORD_PARTS; i++) {
        parts[i].shape = shape_move(parts[i].shape, guard_move.x, guard_move.y);
    }
    const Point pommel_move = to_pixel_middle(&parts[3].shape);
    parts[3].shape = shape_move(parts[3].shape, pommel_move.x, pommel_move.y);
}
