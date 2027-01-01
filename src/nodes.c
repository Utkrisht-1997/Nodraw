// SPDX-License-Identifier: GPL-3.0-or-later
#include "nodes.h"

#include "bend.h"
#include "letters.h"

#include "curve.h"
#include "seed.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LAYERS 1024

// In the order of the choices of Shade. All of them are equally long and equally high, except
// the last, so that a flat surface doesn't change.
#define DIAGONAL 1.4142135623730951
static const Light lights[] = {{-1, -1, 1}, {0, -DIAGONAL, 1}, {1, -1, 1}, {DIAGONAL, 0, 1}, {1, 1, 1},
    {0, DIAGONAL, 1}, {-1, 1, 1}, {-DIAGONAL, 0, 1}, {0, 0, 1}};

// Enough to look round at any size that fits into a picture.
#define CIRCLE_POINTS 64

// Every kind of node has a function like this one.
typedef bool (*NodeFunction)(const double *settings, const Value *const *inputs, Value *output);

static double find_depth(const Part *layer);

// Shapes hang down from (0, 0). This puts their middle there, like that of every object.
static bool give_part(Part part, Value *output)
{
    double height = 0;
    for (int i = 0; i < part.shape.count; i++) {
        height = fmax(height, part.shape.points[i].y);
    }
    part.shape = shape_move(part.shape, 0, -height / 2);
    return object_create(&output->object, &part, 1);
}

// Until it goes through a Material node, every basic shape is made of steel.
static Part steel_part(Shape shape, double width, double height, const double *settings)
{
    const double thickness = settings[0];
    const SurfaceKind surface = settings[1] == SHAPE_FLAT ? SURFACE_FLAT : SURFACE_ROUND;
    Part part = {shape, {surface, fmin(width, height) / 2}, MATERIAL_STEEL};
    // If nothing is left to be empty, it is a full shape.
    if (thickness > 0 && thickness < find_depth(&part)) {
        part.shape.thickness = thickness;
        part.surface.size = thickness / 2;
    }
    return part;
}

static bool run_rectangle(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    const double half = settings[0] / 2, height = settings[1];
    const Shape shape = {{{-half, 0}, {half, 0}, {half, height}, {-half, height}}, 4};
    return give_part(steel_part(shape, settings[0], height, settings + 2), output);
}

static bool run_ellipse(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    Shape shape = {0};
    // A circle that is one wide and one high, stretched to its size.
    for (int i = 0; i < CIRCLE_POINTS; i++) {
        const Point corner = point_rotate((Point){0, 0}, (Point){0, 0.5}, 360.0 * i / CIRCLE_POINTS);
        shape_add(&shape, (Point){corner.x * settings[0], corner.y * settings[1]});
    }
    return give_part(steel_part(shape, settings[0], settings[1], settings + 2), output);
}

static bool run_polygon(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    const int corners = (int)lround(settings[2]);
    // Slightly larger, so that pixels exactly on an edge belong to it on every side.
    const double width = settings[0] + 0.01, height = settings[1] + 0.01;
    Point points[SHAPE_MAX_POINTS];
    double right = 0, bottom = 0;
    for (int i = 0; i < corners; i++) {
        points[i] = point_rotate((Point){0, 0}, (Point){0, 0.5}, 360.0 * i / corners);
        right = fmax(right, points[i].x);
        bottom = fmax(bottom, points[i].y);
    }
    Shape shape = {0};
    for (int i = 0; i < corners; i++) {
        // Stretched, because most polygons don't fill the circle around them.
        const Point a = {points[i].x / right / 2 * width, points[i].y / bottom * height};
        const Point next = points[(i + 1) % corners];
        const Point b = {next.x / right / 2 * width, next.y / bottom * height};
        shape_add(&shape, a);
        // Between two corners, a star has another one, closer to the middle.
        const double middle = 0.5 / bottom * height, stay = 1 - settings[3];
        shape_add(&shape, (Point){(a.x + b.x) / 2 * stay, middle + ((a.y + b.y) / 2 - middle) * stay});
    }
    return give_part(steel_part(shape, width, height, settings + 4), output);
}

// Every object keeps its own groups, so that it looks the same next to others. Next is the first free number.
static void separate(Part *layers, int count, int *next)
{
    const int first = *next;
    for (int i = 0; i < count; i++) {
        layers[i].group += first;
        layers[i].crown += layers[i].crown > 0 ? first : 0;
        // Attached layers have the group of another one, so the last layer may not have the last group.
        *next = layers[i].group >= *next ? layers[i].group + 1 : *next;
        *next = layers[i].crown > *next ? layers[i].crown : *next;
    }
}

// Puts the layers of all inputs into one object, the first input at the back. Each section
// is the part of it that came from one input, so sections must not be freed.
static bool join_inputs(const Value *const *inputs, Object *object, Object sections[NODE_MAX_INPUTS])
{
    int count = 0;
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        count += inputs[i] != NULL ? inputs[i]->object.count : 0;
    }
    // Joining the same object again and again makes it many times larger each time.
    if (count == 0 || count > MAX_LAYERS) {
        return count == 0;
    }
    // Cut adds one more.
    Part *layers = malloc(((size_t)count + 1) * sizeof(Part));
    if (layers == NULL) {
        return false;
    }
    *object = (Object){layers, count};
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        if (inputs[i] != NULL && inputs[i]->object.count > 0) {
            sections[i] = (Object){layers, inputs[i]->object.count};
            memcpy(layers, inputs[i]->object.layers, (size_t)sections[i].count * sizeof(Part));
            layers += sections[i].count;
        }
    }
    int next = 0;
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        separate(sections[i].layers, sections[i].count, &next);
    }
    return true;
}

typedef struct {
    double left, right, top, bottom;
} Box;

// Cutters don't count, because they are never visible.
static Box box_around(const Part *layers, int count)
{
    Box box = {INFINITY, -INFINITY, INFINITY, -INFINITY};
    for (int i = 0; i < count; i++) {
        for (int j = 0; !layers[i].cutter && j < layers[i].shape.count; j++) {
            const Point corner = layers[i].shape.points[j];
            box.left = fmin(box.left, corner.x);
            box.right = fmax(box.right, corner.x);
            box.top = fmin(box.top, corner.y);
            box.bottom = fmax(box.bottom, corner.y);
        }
    }
    return box;
}

static void move_object(Object *object, double right, double down)
{
    for (int i = 0; i < object->count; i++) {
        object->layers[i].shape = shape_move(object->layers[i].shape, right, down);
    }
}

// Left becomes up and right becomes down, so that both directions need only one calculation.
static void swap_axes(Object *object)
{
    for (int i = 0; i < object->count; i++) {
        Shape *shape = &object->layers[i].shape;
        for (int j = 0; j < shape->count; j++) {
            shape->points[j] = (Point){shape->points[j].y, shape->points[j].x};
        }
        for (int j = 0; j < GUIDE_COUNT; j++) {
            shape->guides[j] = (Point){shape->guides[j].y, shape->guides[j].x};
        }
    }
}

static bool is_covered(const Object *object, Point point)
{
    bool covered = false;
    for (int i = 0; i < object->count; i++) {
        covered = covered || (!object->layers[i].cutter && shape_contains(&object->layers[i].shape, point));
    }
    return covered;
}

// Marks the flat sides that end inside the other object, so that the surface doesn't go down there.
static void join_sides(Object *object, const Object *other, double outside)
{
    for (int i = 0; i < object->count; i++) {
        Shape *shape = &object->layers[i].shape;
        for (int j = 0; j < shape->count; j++) {
            const Point a = shape->points[j], b = shape->points[(j + 1) % shape->count];
            // Not exactly at the corners, because those can lie on the edge of the other one.
            const Point first = {a.x + (b.x - a.x) * 0.1, a.y + outside};
            const Point last = {a.x + (b.x - a.x) * 0.9, a.y + outside};
            if (fabs(a.y - b.y) < 1e-6 && is_covered(other, first) && is_covered(other, last)) {
                shape->joined[j] = true;
            }
        }
    }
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

// How far the lower object must move down to meet the upper one. Round objects sink in a
// little, so that they don't touch at a single point only.
static double object_drop(const Object *upper, const Object *lower)
{
    const Box above = box_around(upper->layers, upper->count), below = box_around(lower->layers, lower->count);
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

// Puts an object next to the one it is attached to, after that one is in its own place.
static void attach(const Node *node, Object sections[NODE_MAX_INPUTS], int input, bool done[NODE_MAX_INPUTS])
{
    const Attachment *attached = &node->attached[input];
    Object *object = &sections[input];
    if (done[input] || attached->side == SIDE_NONE || object->count == 0 || sections[attached->to].count == 0) {
        return;
    }
    done[input] = true;
    attach(node, sections, attached->to, done);
    Object *other = &sections[attached->to];
    const Box box = box_around(other->layers, other->count);
    const bool sideways = attached->side == SIDE_LEFT || attached->side == SIDE_RIGHT;
    // Before the two meet, because how far a round object sinks in depends on where it is.
    const double shift = attached->side == SIDE_MIDDLE ? 0 : attached->shift;
    move_object(object, (box.left + box.right) / 2 + (sideways ? 0 : shift),
        (box.top + box.bottom) / 2 + (sideways ? shift : 0));
    if (attached->side != SIDE_MIDDLE) {
        const bool before = attached->side == SIDE_ABOVE || attached->side == SIDE_LEFT;
        if (sideways) {
            swap_axes(object);
            swap_axes(other);
        }
        const double drop = before ? -object_drop(object, other) - attached->distance
                                   : object_drop(other, object) + attached->distance;
        move_object(object, 0, drop);
        join_sides(object, other, before ? 0.1 : -0.1);
        join_sides(other, object, before ? -0.1 : 0.1);
        if (sideways) {
            swap_axes(object);
            swap_axes(other);
        }
    }
    // Both line up with the pixels together, or a gap could open between them.
    for (int i = 0; i < object->count; i++) {
        object->layers[i].group = other->layers[0].group;
        object->layers[i].attached = true;
    }
}

static bool run_combine(const Node *node, const Value *const *inputs, Value *output)
{
    Object sections[NODE_MAX_INPUTS] = {0};
    if (!join_inputs(inputs, &output->object, sections)) {
        return false;
    }
    bool done[NODE_MAX_INPUTS] = {false};
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        attach(node, sections, i, done);
    }
    return true;
}

static bool run_cut(const double *settings, const Value *const *inputs, Value *output)
{
    (void)settings;
    Object sections[NODE_MAX_INPUTS] = {0};
    Object *object = &output->object;
    if (!join_inputs(inputs, object, sections)) {
        return false;
    }
    if (sections[0].count == 0) {
        // There is nothing to cut, and the cutter must not appear instead.
        object->count = 0;
    } else if (sections[1].count > 0) {
        for (int i = 0; i < sections[1].count; i++) {
            sections[1].layers[i].cutter = true;
        }
        object->layers[object->count] = (Part){.around = object->count, .cutters = sections[1].count};
        object->count++;
    }
    return true;
}

// Changes nothing. Only its name and its place in the graph matter.
static bool run_layer(const double *settings, const Value *const *inputs, Value *output)
{
    (void)settings;
    return object_create(&output->object, inputs[0]->object.layers, inputs[0]->object.count);
}

static bool run_move(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    for (int i = 0; i < object->count; i++) {
        object->layers[i].shape = shape_move(object->layers[i].shape, settings[0], settings[1]);
    }
    return true;
}

// Moves the middle of the whole object to (0, 0), which is the middle of the canvas.
static bool run_center(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    const Box box = box_around(object->layers, object->count);
    // Without any corners, the box has no size and no middle.
    if (box.left <= box.right) {
        move_object(object, settings[0] == 2 ? 0 : -(box.left + box.right) / 2,
            settings[0] == 1 ? 0 : -(box.top + box.bottom) / 2);
    }
    return true;
}

static void rotate_layers(Object *object, const double *settings, double degrees)
{
    for (int i = 0; i < object->count; i++) {
        object->layers[i].shape = shape_rotate(object->layers[i].shape, (Point){settings[1], settings[2]}, degrees);
        object->layers[i].turned += degrees;
    }
}

static bool place_groups(Object *object, Point center);

// Moves the layers by a share of what lines the source up with the pixels, if it is turned by this angle.
static bool line_up(Object *object, const Object *source, const double *settings, double degrees, double share)
{
    Object turned, placed = {0};
    bool made = object_create(&turned, source->layers, source->count);
    rotate_layers(&turned, settings, degrees);
    made = made && object_create(&placed, turned.layers, turned.count) && place_groups(&placed, (Point){0, 0});
    for (int i = 0; made && i < object->count; i++) {
        const Point from = turned.layers[i].shape.points[0], to = placed.layers[i].shape.points[0];
        object->layers[i].shape = shape_move(object->layers[i].shape, (to.x - from.x) * share, (to.y - from.y) * share);
    }
    object_free(&turned);
    object_free(&placed);
    return made;
}

// The settings are the degrees and the point.
static bool turn_object(const Object *source, const double *settings, Object *output)
{
    if (!object_create(output, source->layers, source->count)) {
        return false;
    }
    rotate_layers(output, settings, settings[0]);
    // Turned shapes only line up with the pixels at 0, 45, 90 and so on. In between, they get there evenly, because
    // doing it at every angle would make them shake.
    const double before = floor(settings[0] / 45) * 45, share = (settings[0] - before) / 45;
    return share == 0 || (line_up(output, source, settings, before, 1 - share)
        && line_up(output, source, settings, before + 45, share));
}

static bool run_rotate(const double *settings, const Value *const *inputs, Value *output)
{
    const Point point = inputs[1] != NULL ? inputs[1]->axis.point : (Point){settings[1], settings[2]};
    return turn_object(&inputs[0]->object, (double[]){settings[0], point.x, point.y}, &output->object);
}

static double narrow_side(const Part *layer)
{
    const Box box = box_around(layer, 1);
    return fmin(box.right - box.left, box.bottom - box.top);
}

static bool run_scale(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    const double wider = settings[0] / 100 * settings[1] / 100, higher = settings[0] / 100 * settings[2] / 100;
    for (int i = 0; i < object->count; i++) {
        Shape *shape = &object->layers[i].shape;
        const double before = narrow_side(&object->layers[i]);
        for (int j = 0; j < shape->count; j++) {
            shape->points[j] = (Point){shape->points[j].x * wider, shape->points[j].y * higher};
        }
        for (int j = 0; j < GUIDE_COUNT; j++) {
            shape->guides[j] = (Point){shape->guides[j].x * wider, shape->guides[j].y * higher};
        }
        // Otherwise a larger ball would become flat in the middle.
        if (before > 0) {
            object->layers[i].surface.size *= narrow_side(&object->layers[i]) / before;
            shape->thickness *= narrow_side(&object->layers[i]) / before;
        }
    }
    return true;
}

static bool run_mirror(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    const bool sideways = settings[0] == 0 || inputs[1] != NULL;
    const double x_sign = sideways ? -1 : 1;
    for (int i = 0; i < object->count; i++) {
        Shape *shape = &object->layers[i].shape;
        for (int j = 0; j < shape->count; j++) {
            shape->points[j] = (Point){shape->points[j].x * x_sign, shape->points[j].y * -x_sign};
        }
        for (int j = 0; j < GUIDE_COUNT; j++) {
            shape->guides[j] = (Point){shape->guides[j].x * x_sign, shape->guides[j].y * -x_sign};
        }
        object->layers[i].turned *= -1;
    }
    if (inputs[1] == NULL) {
        return true;
    }
    // Any other line gives the same as an upright one through its point, and then turning by twice its angle.
    const Axis axis = inputs[1]->axis;
    Object upright = *object;
    move_object(&upright, 2 * axis.point.x, 0);
    const bool made = turn_object(&upright, (double[]){2 * axis.degrees, axis.point.x, axis.point.y}, object);
    object_free(&upright);
    return made;
}

// Makes several copies, which are next to each other in memory. If there are too many, the last ones are missing.
static int copy_object(const Object *source, int copies, Object *output)
{
    *output = (Object){0};
    copies = source->count > 0 && copies > MAX_LAYERS / source->count ? MAX_LAYERS / source->count : copies;
    // One more than needed, so that an empty object asks for some memory too.
    output->layers = malloc(((size_t)source->count * copies + 1) * sizeof(Part));
    int next = 0;
    for (int i = 0; output->layers != NULL && source->count > 0 && i < copies; i++) {
        memcpy(output->layers + output->count, source->layers, (size_t)source->count * sizeof(Part));
        separate(output->layers + output->count, source->count, &next);
        output->count += source->count;
    }
    return output->layers == NULL ? 0 : copies;
}

// The settings are columns, rows, the way to the next one, the shift of every second row, scatter and seed.
static bool run_repeat(const double *settings, const Value *const *inputs, Value *output)
{
    const Object *source = &inputs[0]->object;
    const int columns = (int)settings[0], rows = (int)settings[1];
    const uint32_t seed = (uint32_t)settings[6];
    const int copies = copy_object(source, columns * rows, &output->object);
    // The middle of all stays in place, but on whole pixels, or the copies would get blurred edges.
    const double left = floor((columns - 1) * settings[2] / 2), up = floor((rows - 1) * settings[3] / 2);
    for (int i = 0; i < copies; i++) {
        Object copy = {output->object.layers + i * source->count, source->count};
        const int row = i / columns;
        const double right = (i % columns) * settings[2] + (row % 2) * settings[4] - left;
        move_object(&copy, right + round((2 * seed_place(seed, i, 0) - 1) * settings[5]),
            row * settings[3] - up + round((2 * seed_place(seed, i, 1) - 1) * settings[5]));
        for (int j = 0; seed > 0 && j < copy.count; j++) {
            Part *layer = &copy.layers[j];
            const uint32_t own = seed * 1000 + (uint32_t)i;
            layer->patches.seed += own;
            layer->spots.seed += own;
            layer->surface.bumps.seed += own;
            layer->shape.rough.seed += own;
        }
    }
    return copies > 0;
}

// Puts copies around a point, the first one above it. The settings are their number, distance and angle, and whether
// they turn.
static bool run_ring(const double *settings, const Value *const *inputs, Value *output)
{
    const Object *source = &inputs[0]->object;
    const Point middle = inputs[1] != NULL ? inputs[1]->axis.point : (Point){0, 0};
    const int copies = copy_object(source, (int)settings[0], &output->object);
    for (int i = 0; i < copies; i++) {
        Object copy = {output->object.layers + i * source->count, source->count};
        const double degrees = settings[2] + 360.0 * i / settings[0];
        const Point place = point_rotate((Point){0, -settings[1]}, (Point){0, 0}, degrees);
        if (settings[3] == 0) {
            rotate_layers(&copy, (double[]){0, 0, 0}, degrees);
        }
        move_object(&copy, middle.x + place.x, middle.y + place.y);
    }
    return copies > 0;
}

// How far a point is to the right of a line, if right is the direction away from it.
static double distance_right(Point point, Point line, Point right)
{
    return (point.x - line.x) * right.x + (point.y - line.y) * right.y;
}

static bool run_axis(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    output->axis = (Axis){{settings[0], settings[1]}, settings[2]};
    return true;
}

// How an object that is turned around an axis looks from the front.
typedef struct {
    Point line, right, down; // Down goes along the axis, and right goes away from it.
    double front, side;      // How wide one pixel of the front looks, and how wide the whole side does.
} View3D;

static Point squeeze(const View3D *view, Point point, double middle, double stay)
{
    const double far = distance_right(point, view->line, view->right);
    const double move = middle * view->front + (far - middle) * stay - far;
    return point_move(point, view->right.x * move, view->right.y * move);
}

// 1 if this side of the shape is on the right of it, -1 if it is on the left, or 0 if it goes straight across.
static int facing(const View3D *view, const Shape *shape, int side)
{
    double area = 0;
    for (int i = 0; i < shape->count; i++) {
        const Point a = shape->points[i], b = shape->points[(i + 1) % shape->count];
        area += a.x * b.y - b.x * a.y;
    }
    const double along = distance_right(shape->points[(side + 1) % shape->count], shape->points[side], view->down);
    const double right = area * view->front > 0 ? along : -along;
    return right > 1e-9 ? 1 : right < -1e-9 ? -1 : 0;
}

// Moves the left and the right of a squeezed shape apart, so that its side can be seen between them.
static Shape add_side(const View3D *view, const Shape *old)
{
    Shape shape = {.thickness = old->thickness, .rough = old->rough, .marked = old->marked};
    for (int i = 0; i < GUIDE_COUNT; i++) {
        shape.guides[i] = squeeze(view, old->guides[i], 0, view->front);
    }
    int room = CIRCLE_POINTS - old->count;
    int before = old->count > 0 ? facing(view, old, old->count - 1) : 0;
    for (int i = 0; i < old->count; i++) {
        const Point corner = squeeze(view, old->points[i], 0, view->front);
        const int after = facing(view, old, i);
        const double left = (before != 0 ? before : after) * view->side / 2;
        const double right = (after != 0 ? after : before) * view->side / 2;
        // Only at the top and at the bottom. A round shape has no room, but its corners are close together.
        if (left != right && room-- > 0) {
            shape_add(&shape, point_move(corner, view->right.x * left, view->right.y * left));
        }
        shape.joined[shape.count] = old->joined[i];
        shape_add(&shape, point_move(corner, view->right.x * right, view->right.y * right));
        before = after;
    }
    return shape;
}

// A hole gets narrower instead, because its side covers a part of it.
static Shape cover_side(const View3D *view, const Shape *old)
{
    double low = INFINITY, high = -INFINITY;
    for (int i = 0; i < old->count; i++) {
        low = fmin(low, distance_right(old->points[i], view->line, view->right));
        high = fmax(high, distance_right(old->points[i], view->line, view->right));
    }
    Shape shape = *old;
    const double stay = fmax(0.01, fabs(view->front) - view->side / fmax(0.01, high - low));
    for (int i = 0; i < old->count; i++) {
        shape.points[i] = squeeze(view, old->points[i], (low + high) / 2, copysign(stay, view->front));
    }
    return shape;
}

static bool run_bend(const double *settings, const Value *const *inputs, Value *output)
{
    static const Point sides[] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
    const Point point = inputs[1] != NULL ? inputs[1]->axis.point : (Point){settings[2], settings[3]};
    const Joint joint = {point, sides[(int)settings[1]], settings[0]};
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    // Straight parts line up with the pixels first. While they bend, they would shake.
    if (joint.degrees == 0 || !place_groups(object, (Point){0, 0})) {
        return joint.degrees == 0;
    }
    for (int i = 0; i < object->count; i++) {
        Part *layer = &object->layers[i];
        layer->exact = true;
        if (joint_is_in(&joint, &layer->shape)) {
            layer->shape = joint_bend(&joint, &layer->shape);
        } else if (joint_moves(&joint, &layer->shape)) {
            layer->shape = shape_rotate(layer->shape, joint.point, joint.degrees);
            layer->turned += joint.degrees;
        }
    }
    return true;
}

static bool run_text(const Node *node, Value *output)
{
    Part parts[(NODE_TEXT_SIZE - 1) * LETTER_MAX_PARTS];
    const double size = node->settings[1], spacing = node->settings[2];
    int count = 0;
    double right = 0;
    for (const char *letter = node->text; *letter != '\0'; letter++) {
        Shape shapes[LETTER_MAX_PARTS];
        const int found = letter_shapes(*letter, size, shapes);
        for (int i = 0; i < found; i++) {
            const Shape shape = shape_move(shapes[i], right, 0);
            parts[count++] = (Part){shape, {SURFACE_FLAT, size / 2}, MATERIAL_STEEL};
        }
        right += letter_width(*letter) * size + spacing;
    }
    // Whole pixels, so that all letters look the same. The lower end of a g doesn't count.
    const double left = floor((right - spacing) / 2), up = floor((LETTER_HEIGHT - 2) * size / 2);
    for (int i = 0; i < count; i++) {
        parts[i].shape = shape_move(parts[i].shape, -left, -up);
        parts[i].exact = parts[i].letter = true;
    }
    return object_create(&output->object, parts, count);
}

static bool run_paint(const Node *node, Value *output)
{
    const Painting *painting = painting_get((int)node->settings[1]);
    const double left = painting->left, top = painting->top;
    // An empty one still has a place, so that you can paint where it is.
    const double right = left + fmax(painting->width, 1), bottom = top + fmax(painting->height, 1);
    const double narrow = fmin(right - left, bottom - top) / 2;
    Part part = {.shape = {{{left, top}, {right, top}, {right, bottom}, {left, bottom}}, 4, .painting = painting},
        .surface = {SURFACE_FLAT, fmin(narrow, painting_deepest(painting))}, .material = MATERIAL_STEEL,
        .painted = 1 + (int)node->settings[0], .custom = true, .exact = true, .letter = true};
    shape_start_grain(&part.shape);
    // The same reason as for a curve.
    part.shape = shape_move(part.shape, 0.0000001, 0.0000001);
    return object_create(&output->object, &part, 1);
}

static bool run_rotate_3d(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    const Axis axis = inputs[1] != NULL ? inputs[1]->axis : (Axis){{0, 0}, 0};
    const Point none = {0, 0}, seen = point_rotate((Point){1, 0}, none, settings[0]);
    const View3D view = {axis.point, point_rotate((Point){1, 0}, none, axis.degrees),
        point_rotate((Point){0, 1}, none, axis.degrees), seen.x, fabs(seen.y) * settings[1]};
    for (int i = 0; i < object->count; i++) {
        Part *layer = &object->layers[i];
        const double before = narrow_side(layer);
        layer->shape = layer->cutter ? cover_side(&view, &layer->shape) : add_side(&view, &layer->shape);
        if (before > 0) {
            layer->surface.size *= narrow_side(layer) / before;
            layer->shape.thickness *= narrow_side(layer) / before;
        }
        // From behind, it is mirrored.
        layer->turned = view.front < 0 ? 2 * axis.degrees - layer->turned : layer->turned;
    }
    return true;
}

// The box around the whole object, seen from its narrow end.
typedef struct {
    bool sideways;
    double end, start; // The object begins to get narrower at start.
    double middle, amount;
} Taper;

// 0 where the object begins to get narrower, 1 at the narrow end, and below 0 before that.
static double taper_progress(const Taper *taper, Point point)
{
    return ((taper->sideways ? point.x : point.y) - taper->start) / (taper->end - taper->start);
}

static Point taper_point(const Taper *taper, Point point)
{
    double *across = taper->sideways ? &point.y : &point.x;
    const double stay = 1 - taper->amount * fmax(0, taper_progress(taper, point));
    const double away = (*across - taper->middle) * stay;
    // Slightly wider, so that pixels exactly on an edge belong to it on both sides.
    *across = taper->middle + away + copysign(0.005, away);
    return point;
}

static Shape taper_shape(const Taper *taper, const Shape *old)
{
    Shape shape = {.thickness = old->thickness, .rough = old->rough, .marked = old->marked};
    for (int i = 0; i < GUIDE_COUNT; i++) {
        shape.guides[i] = taper_point(taper, old->guides[i]);
    }
    // A side that crosses the start needs a corner there, or it could not bend.
    int room = CIRCLE_POINTS - old->count;
    for (int i = 0; i < old->count; i++) {
        const Point a = old->points[i], b = old->points[(i + 1) % old->count];
        shape.joined[shape.count] = old->joined[i];
        shape_add(&shape, taper_point(taper, a));
        const double from = taper_progress(taper, a), to = taper_progress(taper, b);
        if (from * to < 0 && room > 0) {
            const double part = from / (from - to);
            shape.joined[shape.count] = old->joined[i];
            shape_add(&shape, taper_point(taper, (Point){a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part}));
            room--;
        }
    }
    return shape;
}

static bool run_taper(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    const Box box = box_around(object->layers, object->count);
    const int end = (int)settings[2];
    const double ends[] = {box.top, box.bottom, box.left, box.right};
    const double others[] = {box.bottom, box.top, box.right, box.left};
    Taper taper = {end >= 2, ends[end], 0, 0, settings[0] / 100};
    taper.start = ends[end] + (others[end] - ends[end]) * settings[1] / 100;
    taper.middle = taper.sideways ? (box.top + box.bottom) / 2 : (box.left + box.right) / 2;
    for (int i = 0; i < object->count && taper.start != taper.end; i++) {
        Part *layer = &object->layers[i];
        const double before = narrow_side(layer);
        layer->shape = taper_shape(&taper, &layer->shape);
        if (before > 0 && layer->shape.thickness == 0) {
            layer->surface.size *= narrow_side(layer) / before;
        }
    }
    return true;
}

// How far the middle of a layer is from its edge.
static double find_depth(const Part *layer)
{
    enum { STEPS = 32 };
    const Box box = box_around(layer, 1);
    double depth = 0;
    for (int i = 0; i < (STEPS + 1) * (STEPS + 1); i++) {
        const double across = (double)(i % (STEPS + 1)) / STEPS, down = (double)(i / (STEPS + 1)) / STEPS;
        const Point point = {box.left + (box.right - box.left) * across, box.top + (box.bottom - box.top) * down};
        // A ridge is as high as its distance from the edge.
        depth = fmax(depth, surface_height((Surface){SURFACE_RIDGE, 0}, &layer->shape, point));
    }
    return depth;
}

static Color to_color(double value)
{
    const int number = (int)value;
    return (Color){(uint8_t)(number >> 16), (uint8_t)(number >> 8), (uint8_t)number, 255};
}

// The settings are the color itself, then its darkest, dark and brightest shade, and its shine. A plain color only
// has the first one.
static void set_color(const double *settings, bool plain, Object *object)
{
    // The usual number takes the same way as the palettes, which can have eight levels.
    const bool usual = plain
        || (settings[RAMP_DARKS] == 2 && settings[RAMP_LIGHTS] == 1 && settings[RAMP_EDGES] == 0);
    const Ramp ramp = usual ? (Ramp){0} : ramp_make(settings);
    Color shades[PALETTE_SHADES];
    color_shades(to_color(settings[0]), shades);
    // Setting 0 is shade 2, the colour itself.
    static const int places[] = {2, 0, 1, 3};
    for (int i = 1; i < PALETTE_SHADES; i++) {
        if (plain || settings[i] >= 0) {
            shades[places[i]] = to_color(settings[plain ? 0 : i]);
        }
    }
    for (int i = 0; i < object->count; i++) {
        memcpy(object->layers[i].own, shades, sizeof(shades));
        object->layers[i].ramp = ramp;
        object->layers[i].gradient.steps = object->layers[i].painted = 0;
        object->layers[i].custom = true;
        object->layers[i].shine = plain ? 0 : settings[PALETTE_SHADES] / 100;
    }
}

static bool run_material(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    // Choice 0 keeps what each layer has.
    const bool custom = settings[0] == MATERIAL_CUSTOM;
    if (custom) {
        set_color(settings + MATERIAL_COLORS, false, object);
    }
    const int material = custom ? -1 : (int)settings[0] - 1, surface = (int)settings[1] - 1;
    for (int i = 0; i < object->count; i++) {
        if (material >= 0) {
            object->layers[i].material = (Material)material;
            memset(object->layers[i].own, 0, sizeof(object->layers[i].own));
            object->layers[i].ramp.used = false;
            object->layers[i].custom = false;
            object->layers[i].painted = 0;
        }
        if (surface >= 0) {
            Surface *own = &object->layers[i].surface;
            *own = (Surface){(SurfaceKind)surface, settings[2], .bumps = own->bumps};
            for (int j = 0; surface == SURFACE_OWN && j < SURFACE_POINTS; j++) {
                own->heights[j] = settings[3 + j] / 100;
            }
            // Otherwise a small shape would never reach the end of the curve.
            own->size = surface == SURFACE_OWN ? fmin(own->size, find_depth(&object->layers[i])) : own->size;
        }
    }
    return true;
}

// The settings are top, right, bottom and left. An edge that is flat already stays flat.
static bool run_edges(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    for (int i = 0; i < object->count; i++) {
        Shape *shape = &object->layers[i].shape;
        double area = 0; // Less than 0 if the corners go around the other way, as after Mirror.
        for (int j = 0; j < shape->count; j++) {
            const Point a = shape->points[j], b = shape->points[(j + 1) % shape->count];
            area += a.x * b.y - b.x * a.y;
        }
        for (int j = 0; j < shape->count; j++) {
            const Point a = shape->points[j], b = shape->points[(j + 1) % shape->count];
            // Points away from the shape. An edge at 45 degrees counts for both of its directions.
            const double right = copysign(1, area) * (b.y - a.y), down = copysign(1, area) * (a.x - b.x);
            const double enough = 0.7 * hypot(right, down);
            shape->joined[j] = shape->joined[j] || (settings[0] != 0 && -down > enough)
                || (settings[1] != 0 && right > enough) || (settings[2] != 0 && down > enough)
                || (settings[3] != 0 && -right > enough);
        }
    }
    return true;
}

static bool run_noise(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    const Noise noise = {settings[1] / 100, settings[2], settings[3], (uint32_t)settings[4]};
    for (int i = 0; i < object->count; i++) {
        shape_start_grain(&object->layers[i].shape);
        Part *layer = &object->layers[i];
        // In the order of the choices.
        Noise *const places[] = {&layer->patches, &layer->surface.bumps, &layer->spots, &layer->shape.rough};
        *places[(int)settings[0]] = noise;
        if (settings[0] == 2) {
            color_shades(to_color(settings[5]), layer->spot_colors);
        }
    }
    return true;
}

// Lines up every group with the pixels. Its layers don't have to be next to each other.
static bool place_groups(Object *object, Point center)
{
    Object group;
    if (!object_create(&group, object->layers, object->count)) {
        return false;
    }
    int groups = 0;
    for (int i = 0; i < object->count; i++) {
        groups = object->layers[i].group >= groups ? object->layers[i].group + 1 : groups;
    }
    for (int number = 0; number < groups; number++) {
        int count = 0, next = 0;
        for (int i = 0; i < object->count; i++) {
            if (object->layers[i].group == number) {
                group.layers[count++] = object->layers[i];
            }
        }
        parts_place(group.layers, count, center);
        for (int i = 0; i < object->count; i++) {
            if (object->layers[i].group == number) {
                object->layers[i] = group.layers[next++];
            }
        }
    }
    object_free(&group);
    return true;
}

static bool shade_layers(Part *layers, int count, const Hole *holes, ShadedImage *shaded);

// Empties every pixel that these layers would fill.
static bool cut_out(Part *layers, int count, ShadedImage *shaded)
{
    ShadedImage hole;
    const bool made = shaded_create_like(&hole, shaded) && shade_layers(layers, count, NULL, &hole)
        && shaded_clean(&hole);
    for (int y = hole.used.top; made && y < hole.used.bottom; y++) {
        for (int x = hole.used.left; x < hole.used.right; x++) {
            const int i = y * shaded->width + x;
            shaded->pixels[i] = hole.pixels[i].filled ? (ShadedPixel){0} : shaded->pixels[i];
        }
    }
    shaded_free(&hole);
    return made;
}

// Shades the layers from back to front. Those with a shadow, a line or a hole get a picture of their
// own first, or it would also change what is behind them. The holes go through all layers.
static bool shade_layers(Part *layers, int count, const Hole *holes, ShadedImage *shaded)
{
    for (int i = 0; i < count; i++) {
        // Several lines and holes can start with the same layer. The last one changes the others.
        int end = i;
        for (int j = i + 1; j < count; j++) {
            end = j - layers[j].around == i ? j : end;
        }
        if (end == i && layers[i].shadow == 0) {
            layers[i].surface.holes = holes;
            part_shade(shaded, &layers[i], lights[layers[i].light]);
            continue;
        }
        if (end == i) {
            ShadedImage front;
            if (!shaded_create_like(&front, shaded)) {
                return false;
            }
            layers[i].surface.holes = holes;
            part_shade(&front, &layers[i], lights[layers[i].light]);
            shaded_cover(shaded, &front);
            shaded_free(&front);
            continue;
        }
        const int cutters = layers[end].cutters;
        const Hole *inner = holes;
        for (int j = end - cutters; j < end; j++) {
            if (!layers[j].hidden && layers[j].shape.count > 0) {
                layers[j].hole = (Hole){&layers[j].shape, inner};
                inner = &layers[j].hole;
            }
        }
        ShadedImage inside;
        const bool made = shaded_create_like(&inside, shaded)
            && shade_layers(&layers[i], end - i - cutters, inner, &inside)
            && (cutters > 0 ? cut_out(&layers[end - cutters], cutters, &inside)
                            : shaded_clean(&inside) && shaded_outline(&inside, layers[end].line));
        if (made) {
            shaded_cover(shaded, &inside);
        }
        shaded_free(&inside);
        if (!made) {
            return false;
        }
        i = end;
    }
    return true;
}

// Puts one dome over all layers that are lit as one. Hidden ones count, so that closing an eye changes no other layer.
static void place_domes(Object *object)
{
    for (int i = 0; i < object->count; i++) {
        const int crown = object->layers[i].crown;
        // Without any share of the light, or when an earlier layer has already made the dome.
        if (object->layers[i].together == 0 || object->layers[i].surface.dome.share > 0) {
            continue;
        }
        Box all = {INFINITY, -INFINITY, INFINITY, -INFINITY};
        for (int j = i; j < object->count; j++) {
            if (object->layers[j].crown == crown) {
                const Box box = box_around(&object->layers[j], 1);
                all = (Box){fmin(all.left, box.left), fmax(all.right, box.right), fmin(all.top, box.top),
                    fmax(all.bottom, box.bottom)};
            }
        }
        const Point middle = {(all.left + all.right) / 2, (all.top + all.bottom) / 2};
        for (int j = i; j < object->count && all.right > all.left && all.bottom > all.top; j++) {
            Part *part = &object->layers[j];
            if (part->crown == crown) {
                // A surface that reaches the middle of its shape also reaches the middle of the dome.
                const double depth = find_depth(part), size = depth > 0 ? part->surface.size / depth : 1;
                part->surface.dome = (Dome){middle, all.right - all.left, all.bottom - all.top, part->together, size};
            }
        }
    }
}

// Makes the patches a little wider or narrower, so that a whole number of them fits into the length.
static int fit_patches(double *size, double length)
{
    const double count = fmax(1, round(length / *size));
    *size = length / count;
    return (int)count;
}

// Lets noise start again where the canvas does. This works if it isn't turned, or by 90 degrees.
static void repeat_noise(Noise *noise, const Shape *shape, Canvas canvas)
{
    const Point *guides = shape->guides;
    const double right = hypot(guides[GRAIN_RIGHT].x - guides[GRAIN].x, guides[GRAIN_RIGHT].y - guides[GRAIN].y);
    const double down = hypot(guides[GRAIN_DOWN].x - guides[GRAIN].x, guides[GRAIN_DOWN].y - guides[GRAIN].y);
    const bool lies = fabs(guides[GRAIN_RIGHT].x - guides[GRAIN].x) < right / 2;
    if (noise->amount == 0 || right == 0 || down == 0) {
        return;
    }
    if (lies ? canvas.down : canvas.across) {
        noise->columns = fit_patches(&noise->width, (lies ? canvas.height : canvas.width) / right);
    }
    if (lies ? canvas.across : canvas.down) {
        noise->rows = fit_patches(&noise->height, (lies ? canvas.width : canvas.height) / down);
    }
}

bool object_shade(const Object *object, Canvas canvas, ShadedImage *shaded)
{
    // A copy, because other nodes may use the same object.
    Object placed;
    if (!object_create(&placed, object->layers, object->count)) {
        return false;
    }
    bool created = place_groups(&placed, (Point){canvas.width / 2.0, canvas.height / 2.0})
        && shaded_create(shaded, canvas.width, canvas.height);
    shaded->across = canvas.across;
    shaded->down = canvas.down;
    shaded->fine = canvas.fine;
    place_domes(&placed);
    for (int i = 0; created && i < placed.count; i++) {
        Part *part = &placed.layers[i];
        repeat_noise(&part->patches, &part->shape, canvas);
        repeat_noise(&part->spots, &part->shape, canvas);
        repeat_noise(&part->surface.bumps, &part->shape, canvas);
        repeat_noise(&part->shape.rough, &part->shape, canvas);
        // A color of its own doesn't follow the palette.
        if (part->palette != NULL && part->own[0].a == 0) {
            memcpy(part->own, part->palette->colors[part->material], sizeof(part->own));
        }
    }
    created = created && shade_layers(placed.layers, placed.count, NULL, shaded);
    object_free(&placed);
    return created;
}

int object_marks(const Object *object, Canvas canvas, Line *marks, int count, int max)
{
    for (int i = 0; i < object->count; i++) {
        const Shape *shape = &object->layers[i].shape;
        // Without lining up with the pixels, or it would jump at 0 and 90 degrees.
        const Line mark = {point_move(shape->guides[MARK_FROM], canvas.width / 2.0, canvas.height / 2.0),
            point_move(shape->guides[MARK_TO], canvas.width / 2.0, canvas.height / 2.0),
            point_move(shape->guides[MARK_DOWN], canvas.width / 2.0, canvas.height / 2.0)};
        bool wanted = shape->marked && shape->count > 0 && !object->layers[i].hidden && count < max;
        // Every layer of an object has the same mark.
        for (int j = 0; j < count; j++) {
            wanted = wanted && (hypot(mark.from.x - marks[j].from.x, mark.from.y - marks[j].from.y) > 0.5
                || hypot(mark.to.x - marks[j].to.x, mark.to.y - marks[j].to.y) > 0.5);
        }
        if (wanted) {
            marks[count++] = mark;
        }
    }
    return count;
}

bool object_draw(const Object *object, Canvas canvas, Drawing drawing, Image *image)
{
    *image = (Image){0};
    ShadedImage shaded;
    // Not only where a line is drawn: art without an outline needs to be cleaned too.
    const bool made = object_shade(object, canvas, &shaded) && shaded_clean(&shaded)
        && image_create(image, canvas.width, canvas.height);
    if (made) {
        shaded_draw(&shaded, &PALETTE_CLASSIC, drawing, image);
    }
    shaded_free(&shaded);
    return made;
}

static const Palette *to_palette(double choice)
{
    return choice < 1 ? &PALETTE_CLASSIC : &PALETTE_FIRE;
}

static bool run_colorize(const double *settings, const Value *const *inputs, Value *output)
{
    if (!object_create(&output->object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    if (settings[0] >= 2) {
        set_color(settings + 1, settings[0] >= 3, &output->object);
        return true;
    }
    for (int i = 0; i < output->object.count; i++) {
        Part *part = &output->object.layers[i];
        part->palette = to_palette(settings[0]);
        // The last node counts, so a color from an earlier one must go.
        memset(part->own, 0, sizeof(part->own));
        part->ramp.used = false;
        part->gradient.steps = part->painted = 0;
        part->custom = false;
    }
    return true;
}

static Color mix(Color a, Color b, double part)
{
    return (Color){(uint8_t)lround(a.r + (b.r - a.r) * part), (uint8_t)lround(a.g + (b.g - a.g) * part),
        (uint8_t)lround(a.b + (b.b - a.b) * part), 255};
}

// The settings are the kind, the colors at the start, in the middle and at the end, the number of steps, how they meet,
// and the direction. The whole object has one gradient, from one side to the other.
static bool run_gradient(const double *settings, const Value *const *inputs, Value *output)
{
    Object *object = &output->object;
    if (!object_create(object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    Gradient gradient = {(int)settings[4], .round = settings[0] == 1, .checkered = settings[5] == 1};
    const Color start = to_color(settings[1]), end = to_color(settings[3]);
    const Color middle = settings[2] < 0 ? mix(start, end, 0.5) : to_color(settings[2]);
    for (int i = 0; i < gradient.steps; i++) {
        const double along = 2.0 * i / (gradient.steps - 1);
        gradient.colors[i] = along < 1 ? mix(start, middle, along) : mix(middle, end, along - 1);
    }
    const Box box = box_around(object->layers, object->count);
    const double right = (box.right - box.left) / 2, down = (box.bottom - box.top) / 2;
    const Point center = {box.left + right, box.top + down};
    const Point way = point_rotate((Point){0, 1}, (Point){0, 0}, settings[6]);
    // As far as the corner that is the furthest away in this direction.
    const double half = gradient.round ? fmax(right, down) : fabs(way.x) * right + fabs(way.y) * down;
    const Point from = gradient.round ? center : point_move(center, -way.x * half, -way.y * half);
    const Point to = point_move(center, way.x * half, way.y * half);
    for (int i = 0; i < object->count; i++) {
        Part *layer = &object->layers[i];
        shape_start_grain(&layer->shape);
        gradient.from = shape_grain(&layer->shape, from);
        gradient.to = shape_grain(&layer->shape, to);
        layer->gradient = gradient;
        layer->painted = 0;
        layer->shine = layer->custom ? layer->shine : 0;
        layer->custom = true;
    }
    return true;
}

// The pixels are made later, so that Combine can still put the parts together.
static bool run_shade(const double *settings, const Value *const *inputs, Value *output)
{
    if (!object_create(&output->object, inputs[0]->object.layers, inputs[0]->object.count)) {
        return false;
    }
    for (int i = 0; i < output->object.count; i++) {
        Part *part = &output->object.layers[i];
        part->light = (int)settings[0];
        part->crown = 1;
        part->together = settings[1] / 100;
        part->shadow = (int)settings[2];
        part->raised = settings[3];
    }
    return true;
}

// Gives a copy of its image. Being the end of the graph is all that is special.
static bool run_output(const double *settings, const Value *const *inputs, Value *output)
{
    (void)settings;
    const Image *image = &inputs[0]->image;
    if (!image_create(&output->image, image->width, image->height)) {
        return false;
    }
    memcpy(output->image.pixels, image->pixels, (size_t)image->width * image->height * sizeof(Color));
    return true;
}

static bool run_outline(const double *settings, const Value *const *inputs, Value *output)
{
    const Object *object = &inputs[0]->object;
    // One more than needed, so that an empty object asks for some memory too.
    Part *layers = malloc(((size_t)object->count + 1) * sizeof(Part));
    if (layers == NULL) {
        return false;
    }
    if (object->count > 0) {
        memcpy(layers, object->layers, (size_t)object->count * sizeof(Part));
    }
    output->object = (Object){layers, object->count};
    if (object->count > 0) {
        layers[object->count] = (Part){.around = object->count, .line = to_color(settings[0]), .layer = NO_NODE};
        output->object.count++;
    }
    return true;
}

static const NodeFunction functions[NODE_KIND_COUNT] = {
    [NODE_RECTANGLE] = run_rectangle,
    [NODE_ELLIPSE] = run_ellipse,
    [NODE_POLYGON] = run_polygon,
    [NODE_CUT] = run_cut,
    [NODE_LAYER] = run_layer,
    [NODE_MOVE] = run_move,
    [NODE_CENTER] = run_center,
    [NODE_ROTATE] = run_rotate,
    [NODE_BEND] = run_bend,
    [NODE_ROTATE_3D] = run_rotate_3d,
    [NODE_SCALE] = run_scale,
    [NODE_MIRROR] = run_mirror,
    [NODE_TAPER] = run_taper,
    [NODE_REPEAT] = run_repeat,
    [NODE_RING] = run_ring,
    [NODE_AXIS] = run_axis,
    [NODE_MATERIAL] = run_material,
    [NODE_EDGES] = run_edges,
    [NODE_NOISE] = run_noise,
    [NODE_SHADE] = run_shade,
    [NODE_COLORIZE] = run_colorize,
    [NODE_GRADIENT] = run_gradient,
    [NODE_OUTLINE] = run_outline,
    [NODE_OUTPUT] = run_output,
};

bool node_run(const Node *node, const Value *const inputs[NODE_MAX_INPUTS], Value *output)
{
    // The only nodes that need more than their settings.
    if (node->kind == NODE_COMBINE) {
        return run_combine(node, inputs, output);
    }
    if (node->kind == NODE_CURVE) {
        const Part part = curve_part(node);
        return object_create(&output->object, &part, 1);
    }
    if (node->kind == NODE_TEXT) {
        return run_text(node, output);
    }
    if (node->kind == NODE_PAINT) {
        return run_paint(node, output);
    }
    return functions[node->kind](node->settings, inputs, output);
}

void value_free(NodeKind kind, Value *value)
{
    if (node_info(kind)->output == VALUE_OBJECT || node_info(kind)->output == VALUE_PART) {
        object_free(&value->object);
    } else if (node_info(kind)->output == VALUE_IMAGE) {
        image_free(&value->image);
    }
}
