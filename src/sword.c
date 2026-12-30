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
    return (Part){guard_shape(guard), {SURFACE_BEVEL, 1}, MATERIAL_GOLD, SNAP_LEAD};
}

Part handle_part(Handle handle)
{
    return (Part){handle_shape(handle), {SURFACE_ROUND, handle.width / 2}, MATERIAL_LEATHER};
}

Part pommel_part(Pommel pommel)
{
    return (Part){pommel_shape(pommel), {SURFACE_ROUND, pommel.size / 2}, MATERIAL_GOLD, SNAP_ROUND};
}

typedef struct {
    double left, right, top, bottom;
} Box;

static Box box_of(const Object *object)
{
    Box box = {INFINITY, -INFINITY, INFINITY, -INFINITY};
    for (int i = 0; i < object->count; i++) {
        const Shape *shape = &object->layers[i].shape;
        for (int j = 0; !object->layers[i].cutter && j < shape->count; j++) {
            box.left = fmin(box.left, shape->points[j].x);
            box.right = fmax(box.right, shape->points[j].x);
            box.top = fmin(box.top, shape->points[j].y);
            box.bottom = fmax(box.bottom, shape->points[j].y);
        }
    }
    return box;
}

// Where the object begins and ends at this x. It changes nothing if there is nothing.
static void ends_at(const Object *object, double x, double *top, double *bottom)
{
    double highest = INFINITY, lowest = -INFINITY;
    for (int i = 0; i < object->count; i++) {
        const Shape *shape = &object->layers[i].shape;
        for (int j = 0; !object->layers[i].cutter && j < shape->count; j++) {
            const Point a = shape->points[j], b = shape->points[(j + 1) % shape->count];
            if ((a.x <= x) != (b.x <= x)) {
                const double y = a.y + (x - a.x) * (b.y - a.y) / (b.x - a.x);
                highest = fmin(highest, y);
                lowest = fmax(lowest, y);
            }
        }
    }
    if (highest <= lowest) {
        *top = highest;
        *bottom = lowest;
    }
}

// How far the lower object must move down to sit below the upper one without a gap.
static double find_drop(const Object *upper, const Object *lower)
{
    const Box above = box_of(upper), below = box_of(lower);
    // Slightly inside, because exactly at the end there may be nothing left.
    const double inside = 1e-9;
    const double corners[] = {fmax(above.left, below.left) + inside, fmin(above.right, below.right) - inside};
    const double touching = above.bottom - below.top;
    double drop = touching;
    for (int i = 0; i < 2; i++) {
        double top = below.top, bottom = above.bottom, unused;
        ends_at(upper, corners[i], &unused, &bottom);
        ends_at(lower, corners[i], &top, &unused);
        drop = fmin(drop, bottom - top);
    }
    // Otherwise two balls of the same size would end up in the same place.
    return fmax(drop, touching - fmax(above.bottom - above.top, below.bottom - below.top) / 2);
}

double object_drop(const Object *upper, const Object *lower)
{
    const Box above = box_of(upper), below = box_of(lower);
    // How much wider the upper one is. If they are about equal, both count as the narrow one.
    const double wider = above.right - above.left - (below.right - below.left);
    const double touching = above.bottom - below.top;
    const double left = fmax(above.left, below.left), right = fmin(above.right, below.right);
    const int steps = 64;
    double drop = touching;
    for (int i = 0; i < steps && left < right; i++) {
        double top = INFINITY, bottom = -INFINITY, unused;
        const double x = left + (right - left) * (i + 0.5) / steps;
        ends_at(upper, x, &unused, &bottom);
        ends_at(lower, x, &top, &unused);
        // The narrow one meets the other with its last row of pixels, so only that row counts.
        const bool last_row = (wider < 0.5 && above.bottom - bottom < 1) || (wider > -0.5 && top - below.top < 1);
        if (last_row && top < INFINITY && bottom > -INFINITY) {
            drop = fmin(drop, bottom - top);
        }
    }
    return drop;
}

static void move_down(Object *object, double distance)
{
    for (int i = 0; i < object->count; i++) {
        object->layers[i].shape = shape_move(object->layers[i].shape, 0, distance);
    }
}

void sword_stack(Object objects[SWORD_PARTS])
{
    double top = INFINITY, bottom = -INFINITY;
    int last = -1;
    for (int i = 0; i < SWORD_PARTS; i++) {
        if (objects[i].count == 0) {
            continue;
        }
        if (last >= 0) {
            move_down(&objects[i], find_drop(&objects[last], &objects[i]));
        }
        const Box box = box_of(&objects[i]);
        top = fmin(top, box.top);
        bottom = fmax(bottom, box.bottom);
        last = i;
    }
    for (int i = 0; i < SWORD_PARTS; i++) {
        move_down(&objects[i], -(top + bottom) / 2);
    }
}

void sword_assemble(Part parts[SWORD_PARTS])
{
    // These objects borrow the parts, so they must not be freed.
    Object objects[SWORD_PARTS];
    for (int i = 0; i < SWORD_PARTS; i++) {
        objects[i] = (Object){&parts[i], parts[i].shape.count > 0 ? 1 : 0};
    }
    sword_stack(objects);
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

void sword_place(Part parts[SWORD_PARTS], Point center, double degrees)
{
    parts_place(parts, SWORD_PARTS, center, degrees);
}
