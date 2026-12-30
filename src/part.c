// SPDX-License-Identifier: GPL-3.0-or-later
#include "part.h"

#include <math.h>
#include <stdlib.h>

const Palette PALETTE_CLASSIC = {{
    [MATERIAL_STEEL] = {{62, 68, 98, 255}, {112, 124, 156, 255}, {168, 184, 206, 255}, {232, 240, 248, 255}},
    [MATERIAL_GOLD] = {{122, 66, 36, 255}, {184, 116, 40, 255}, {232, 178, 64, 255}, {255, 232, 140, 255}},
    [MATERIAL_LEATHER] = {{58, 32, 38, 255}, {96, 54, 44, 255}, {138, 84, 56, 255}, {182, 122, 78, 255}},
}};

const Palette PALETTE_FIRE = {{
    [MATERIAL_STEEL] = {{112, 20, 36, 255}, {206, 52, 32, 255}, {250, 132, 38, 255}, {255, 226, 120, 255}},
    [MATERIAL_GOLD] = {{36, 30, 44, 255}, {62, 54, 72, 255}, {96, 88, 108, 255}, {146, 138, 156, 255}},
    [MATERIAL_LEATHER] = {{30, 20, 28, 255}, {58, 34, 40, 255}, {90, 50, 50, 255}, {128, 76, 64, 255}},
}};

static Point middle_of(const Shape *shape)
{
    Point middle = {0, 0};
    for (int i = 0; i < shape->count; i++) {
        middle.x += shape->points[i].x / shape->count;
        middle.y += shape->points[i].y / shape->count;
    }
    return middle;
}

// How far to move to reach the nearest middle or edge of a pixel.
static double to_pixel(double place, bool edge)
{
    const double half = edge ? 0 : 0.5;
    // Slightly off, so no edge runs exactly through the middle of other pixels.
    const double nudge = 0.0001;
    // Without the second nudge, 15.9999999 would land a whole pixel before 16.
    return floor(place + nudge + 0.5 - half) + half + nudge - place;
}

static Point pixel_move(const Part *part)
{
    const Point middle = middle_of(&part->shape);
    double right = 0, down = 0;
    for (int i = 0; i < part->shape.count; i++) {
        right = fmax(right, fabs(part->shape.points[i].x - middle.x));
        down = fmax(down, fabs(part->shape.points[i].y - middle.y));
    }
    // A shape 6 pixels wide has its middle between two pixels, not on one.
    const bool alone = part->snap == SNAP_ROUND;
    return (Point){
        to_pixel(middle.x, alone && lround(right * 2) % 2 == 0),
        to_pixel(middle.y, alone && lround(down * 2) % 2 == 0),
    };
}

void parts_place(Part *parts, int count, Point center, double degrees)
{
    int leader = -1;
    for (int i = 0; i < count; i++) {
        const Shape turned = shape_rotate(parts[i].shape, (Point){0, 0}, degrees);
        parts[i].shape = shape_move(turned, center.x, center.y);
        const bool leads = parts[i].snap == SNAP_LEAD && (leader < 0 || parts[leader].snap != SNAP_LEAD);
        if (parts[i].shape.count > 0 && (leader < 0 || leads)) {
            leader = i;
        }
    }
    if (leader < 0) {
        return;
    }

    // All parts make the same move first, so no gaps can open between them.
    const Point move = pixel_move(&parts[leader]);
    for (int i = 0; i < count; i++) {
        parts[i].shape = shape_move(parts[i].shape, move.x, move.y);
        if (parts[i].snap == SNAP_ROUND) {
            const Point own = pixel_move(&parts[i]);
            parts[i].shape = shape_move(parts[i].shape, own.x, own.y);
        }
    }
}

bool object_create(Object *object, const Part *parts, int count)
{
    *object = (Object){0};
    // Asking for no memory at all may give NULL, which would look like a failure.
    if (count == 0) {
        return true;
    }
    object->layers = malloc((size_t)count * sizeof(Part));
    if (object->layers == NULL) {
        return false;
    }
    for (int i = 0; i < count; i++) {
        if (parts[i].shape.count > 0) {
            object->layers[object->count] = parts[i];
            object->count++;
        }
    }
    return true;
}

void object_free(Object *object)
{
    free(object->layers);
    *object = (Object){0};
}

bool shaded_create(ShadedImage *shaded, int width, int height)
{
    *shaded = (ShadedImage){0};
    if (width < 1 || height < 1 || width > IMAGE_MAX_SIZE || height > IMAGE_MAX_SIZE) {
        return false;
    }
    shaded->pixels = calloc((size_t)width * height, sizeof(ShadedPixel));
    if (shaded->pixels == NULL) {
        return false;
    }
    shaded->width = width;
    shaded->height = height;
    return true;
}

void shaded_free(ShadedImage *shaded)
{
    free(shaded->pixels);
    *shaded = (ShadedImage){0};
}

void part_shade(ShadedImage *shaded, const Part *part, Light light)
{
    for (int y = 0; y < shaded->height; y++) {
        for (int x = 0; x < shaded->width; x++) {
            const Point middle = {x + 0.5, y + 0.5};
            if (shape_contains(&part->shape, middle)) {
                const int step = shade_step(part->surface, &part->shape, middle, light, PALETTE_SHADES);
                shaded->pixels[y * shaded->width + x] = (ShadedPixel){true, part->material, step};
            }
        }
    }
}

void shaded_color(const ShadedImage *shaded, const Palette *palette, Image *image)
{
    for (int y = 0; y < shaded->height; y++) {
        for (int x = 0; x < shaded->width; x++) {
            const ShadedPixel pixel = shaded->pixels[y * shaded->width + x];
            if (pixel.filled) {
                image_set(image, x, y, palette->colors[pixel.material][pixel.step]);
            }
        }
    }
}
