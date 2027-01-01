// SPDX-License-Identifier: GPL-3.0-or-later
#include "part.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

const Palette PALETTE_CLASSIC = {{
    [MATERIAL_STEEL] = {{62, 68, 98, 255}, {112, 124, 156, 255}, {168, 184, 206, 255}, {232, 240, 248, 255}},
    [MATERIAL_GOLD] = {{122, 66, 36, 255}, {184, 116, 40, 255}, {232, 178, 64, 255}, {255, 232, 140, 255}},
    [MATERIAL_LEATHER] = {{58, 32, 38, 255}, {96, 54, 44, 255}, {138, 84, 56, 255}, {182, 122, 78, 255}},
    [MATERIAL_WOOD] = {{84, 52, 42, 255}, {134, 88, 54, 255}, {182, 130, 78, 255}, {222, 178, 116, 255}},
    [MATERIAL_STONE] = {{66, 62, 74, 255}, {104, 100, 108, 255}, {146, 142, 144, 255}, {192, 190, 184, 255}},
    [MATERIAL_GLASS] = {{38, 92, 140, 255}, {70, 150, 192, 255}, {134, 206, 226, 255}, {224, 250, 252, 255}},
    [MATERIAL_CLOTH] = {{92, 26, 52, 255}, {148, 40, 58, 255}, {200, 62, 66, 255}, {236, 112, 98, 255}},
    [MATERIAL_LEAF] = {{28, 74, 62, 255}, {48, 118, 66, 255}, {96, 166, 70, 255}, {172, 214, 98, 255}},
}};

const Palette PALETTE_FIRE = {{
    [MATERIAL_STEEL] = {{112, 20, 36, 255}, {206, 52, 32, 255}, {250, 132, 38, 255}, {255, 226, 120, 255}},
    [MATERIAL_GOLD] = {{36, 30, 44, 255}, {62, 54, 72, 255}, {96, 88, 108, 255}, {146, 138, 156, 255}},
    [MATERIAL_LEATHER] = {{30, 20, 28, 255}, {58, 34, 40, 255}, {90, 50, 50, 255}, {128, 76, 64, 255}},
    [MATERIAL_WOOD] = {{34, 24, 26, 255}, {66, 42, 36, 255}, {112, 66, 44, 255}, {192, 104, 48, 255}},
    [MATERIAL_STONE] = {{38, 32, 38, 255}, {70, 58, 62, 255}, {108, 88, 86, 255}, {156, 128, 114, 255}},
    [MATERIAL_GLASS] = {{150, 36, 28, 255}, {228, 92, 30, 255}, {255, 176, 58, 255}, {255, 244, 190, 255}},
    [MATERIAL_CLOTH] = {{52, 14, 34, 255}, {96, 20, 38, 255}, {146, 30, 38, 255}, {198, 58, 44, 255}},
    [MATERIAL_LEAF] = {{48, 34, 30, 255}, {92, 58, 34, 255}, {148, 92, 38, 255}, {210, 148, 58, 255}},
}};

static uint8_t to_channel(double value)
{
    return (uint8_t)lround(fmin(255, value));
}

// Mixed with some white, because multiplying alone would leave black as it is.
static uint8_t to_bright(double value, double white)
{
    return to_channel(fmax(value, 0.8 * fmin(255, 1.2 * value) + 0.2 * white));
}

void color_shades(Color color, Color shades[PALETTE_SHADES])
{
    const double r = color.r, g = color.g, b = color.b;
    const double gray = 0.3 * r + 0.6 * g + 0.1 * b;
    // Shadows turn a little blue, and lit places a little yellow, as they do in daylight.
    shades[0] = (Color){to_channel(0.42 * r), to_channel(0.4 * g), to_channel(0.42 * b + 0.1 * gray), 255};
    shades[1] = (Color){to_channel(0.72 * r), to_channel(0.68 * g), to_channel(0.7 * b + 0.05 * gray), 255};
    shades[2] = (Color){color.r, color.g, color.b, 255};
    shades[3] = (Color){to_bright(r, 255), to_bright(g, 250), to_bright(b, 200), 255};
}

// How far to move to reach the nearest middle or edge of a pixel.
static double to_pixel(double place, bool edge)
{
    const double half = edge ? 0 : 0.5;
    // More than this could make the two halves of a shape different.
    const double nudge = 0.0000001;
    // The nudge puts it slightly off, so no edge runs exactly through the middle of other pixels.
    // Without the first one, 15.9999999 would land a whole pixel before 16.
    return floor(place + nudge + 0.5 - half) + half + nudge - place;
}

static Point pixel_move(const Part *part)
{
    // The box around a turned shape has another size at every angle, so it would shake while it turns.
    if (part->exact || fmod(part->turned, 45) != 0) {
        return (Point){0, 0};
    }
    double left = INFINITY, right = -INFINITY, top = INFINITY, bottom = -INFINITY;
    for (int i = 0; i < part->shape.count; i++) {
        left = fmin(left, part->shape.points[i].x);
        right = fmax(right, part->shape.points[i].x);
        top = fmin(top, part->shape.points[i].y);
        bottom = fmax(bottom, part->shape.points[i].y);
    }
    // A shape 6 pixels wide has its middle between two pixels, not on one.
    return (Point){
        to_pixel((left + right) / 2, lround(right - left) % 2 == 0),
        to_pixel((top + bottom) / 2, lround(bottom - top) % 2 == 0),
    };
}

void parts_place(Part *parts, int count, Point center)
{
    int leader = -1;
    for (int i = 0; i < count; i++) {
        parts[i].shape = shape_move(parts[i].shape, center.x, center.y);
        if (parts[i].shape.count == 0) {
            continue;
        }
        // Being attached counts first, so that the order of attached objects doesn't matter.
        if (leader < 0 || (parts[leader].attached && !parts[i].attached)) {
            leader = i;
        }
    }
    if (leader < 0) {
        return;
    }

    // All parts make the same move first, so no gaps can open between them.
    const Point move = pixel_move(&parts[leader]);
    for (int i = 0; i < count; i++) {
        if (parts[i].shape.count == 0) {
            continue;
        }
        parts[i].shape = shape_move(parts[i].shape, move.x, move.y);
        const Point own = pixel_move(&parts[i]);
        parts[i].shape = shape_move(parts[i].shape, own.x, own.y);
    }
}

static void remove_layer(Object *object, int index)
{
    for (int i = index + 1; i < object->count; i++) {
        // A line that went around this layer now goes around one less.
        object->layers[i].around -= i - object->layers[i].around <= index;
    }
    object->count--;
    memmove(&object->layers[index], &object->layers[index + 1], (size_t)(object->count - index) * sizeof(Part));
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
    memcpy(object->layers, parts, (size_t)count * sizeof(Part));
    object->count = count;
    for (int i = 0; i < object->count;) {
        if (object->layers[i].shape.count == 0 && object->layers[i].around == 0) {
            remove_layer(object, i);
        } else {
            i++;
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

bool shaded_create_like(ShadedImage *shaded, const ShadedImage *other)
{
    const bool made = shaded_create(shaded, other->width, other->height);
    shaded->across = other->across;
    shaded->down = other->down;
    shaded->fine = other->fine;
    return made;
}

void shaded_free(ShadedImage *shaded)
{
    free(shaded->pixels);
    *shaded = (ShadedImage){0};
}

void shaded_use(ShadedImage *shaded, int x, int y)
{
    Area *used = &shaded->used;
    if (used->right == 0) {
        *used = (Area){x, x + 1, y, y + 1};
    }
    used->left = x < used->left ? x : used->left;
    used->right = x >= used->right ? x + 1 : used->right;
    used->top = y < used->top ? y : used->top;
    used->bottom = y >= used->bottom ? y + 1 : used->bottom;
}

// Returns -1 outside, unless the picture is repeated there.
static int wrap(int place, int size, bool repeated)
{
    return repeated ? (place % size + size) % size : place >= 0 && place < size ? place : -1;
}

// Returns the number of the pixel, or -1 if it is outside.
static int find_pixel(const ShadedImage *shaded, int x, int y)
{
    const int column = wrap(x, shaded->width, shaded->across), row = wrap(y, shaded->height, shaded->down);
    return column < 0 || row < 0 ? -1 : row * shaded->width + column;
}

static double height_at(const Part *part, Point point)
{
    // What is cut out must not lift anything.
    for (const Hole *hole = part->surface.holes; hole != NULL; hole = hole->next) {
        if (shape_contains(hole->shape, point)) {
            return 0;
        }
    }
    // Without any thickness, a flat part would not stick out from what is behind it.
    return 1 + fmax(0, surface_height(part->surface, &part->shape, point));
}

// How far the front must at least be above this pixel. Layers of the same crown are raised together, not one by one.
static double find_gap(const ShadedPixel *behind, int crown, double raised)
{
    return behind->crown == crown && crown > 0 ? 1 : 1 + raised;
}

// The pixels that a shape can reach. If the picture is repeated, they can be outside of it.
static Area find_range(const ShadedImage *shaded, const Shape *shape)
{
    // A limit, because a large shape could go around a small tile many times.
    const int more_x = shaded->across ? 8 * shaded->width : 0, more_y = shaded->down ? 8 * shaded->height : 0;
    const int right = shaded->width + more_x, bottom = shaded->height + more_y;
    Area range = {right, -more_x, bottom, -more_y};
    for (int i = 0; i < shape->count; i++) {
        // Limited before it becomes an int, because a shape can be very far away.
        const double x = fmax(-more_x, fmin(right, shape->points[i].x));
        const double y = fmax(-more_y, fmin(bottom, shape->points[i].y));
        range.left = (int)fmin(range.left, floor(x));
        range.right = (int)fmax(range.right, ceil(x));
        range.top = (int)fmin(range.top, floor(y));
        range.bottom = (int)fmax(range.bottom, ceil(y));
    }
    return range;
}

// How far to lift the part, so that it lies on what it covers without going through it.
static double find_below(const ShadedImage *shaded, const Part *part, Area range)
{
    double below = part->raised;
    const int width = range.right - range.left, height = range.bottom - range.top;
    for (int j = 0; width > 0 && j < width * height; j++) {
        const int x = range.left + j % width, y = range.top + j / width, i = find_pixel(shaded, x, y);
        const double needed = shaded->pixels[i].height + find_gap(&shaded->pixels[i], part->crown, part->raised);
        const Point middle = {x + 0.5, y + 0.5};
        // The part itself is at least 1 high, so most places can't change anything.
        if (shaded->pixels[i].filled && needed - 1 > below && shape_contains(&part->shape, middle)) {
            const double own = height_at(part, middle);
            below = own > 0 ? fmax(below, needed - own) : below;
        }
    }
    return below;
}

// -1, 0 or 1. The amount is how many of the pixels change, about half of them each way.
static int find_patch(const Part *part, Point point)
{
    if (part->patches.amount == 0) {
        return 0;
    }
    const double noise = noise_at(&part->patches, shape_grain(&part->shape, point));
    return (noise > 1 - part->patches.amount / 2) - (noise < part->patches.amount / 2);
}

// Which step of the gradient this pixel has.
static int find_gradient_step(const Part *part, int x, int y)
{
    const Gradient *gradient = &part->gradient;
    const Point place = shape_grain(&part->shape, (Point){x + 0.5, y + 0.5});
    const Point way = {gradient->to.x - gradient->from.x, gradient->to.y - gradient->from.y};
    const double right = place.x - gradient->from.x, down = place.y - gradient->from.y;
    const double length = fmax(hypot(way.x, way.y), 0.001);
    const double along = gradient->round ? hypot(right, down) : (right * way.x + down * way.y) / length;
    const double exact = along / length * gradient->steps, nearest = floor(exact + 0.5);
    double step = floor(exact);
    // Every second pixel near the next step already has that one, or still has this one.
    if (gradient->checkered && fabs(exact - nearest) < 0.25) {
        step = (x + y) % 2 == 0 ? nearest : nearest - 1;
    }
    return (int)fmin(fmax(step, 0), gradient->steps - 1);
}

static int limit_step(int step, int steps)
{
    return step < 0 ? 0 : step >= steps ? steps - 1 : step;
}

// How many steps this pixel can have.
static int count_steps(const ShadedImage *shaded, const ShadedPixel *pixel)
{
    return pixel->ramp.used ? pixel->ramp.darks + 1 + pixel->ramp.lights : shaded->fine ? FINE_SHADES : PALETTE_SHADES;
}

// One shade of the palette darker or brighter is this many steps.
static int palette_step(const ShadedImage *shaded, const ShadedPixel *pixel)
{
    return pixel->ramp.used ? ramp_jump(&pixel->ramp) : shaded->fine ? FINE_SHADES / PALETTE_SHADES : 1;
}

void part_shade(ShadedImage *shaded, const Part *part, Light light)
{
    if (part->hidden) {
        return;
    }
    const Area range = find_range(shaded, &part->shape);
    const double below = find_below(shaded, part, range);
    for (int y = range.top; y < range.bottom; y++) {
        for (int x = range.left; x < range.right; x++) {
            const Point middle = {x + 0.5, y + 0.5};
            if (shape_contains(&part->shape, middle)) {
                const Light facing = shade_facing(part->surface, &part->shape, middle);
                const int index = find_pixel(shaded, x, y);
                ShadedPixel *pixel = &shaded->pixels[index];
                shaded_use(shaded, index % shaded->width, index / shaded->width);
                const int patch = find_patch(part, middle);
                *pixel = (ShadedPixel){true, part->material, 0, patch,
                    .shadow = part->shadow, .crown = part->crown, .raised = part->raised,
                    .custom = part->custom, .shine = part->shine, .letter = part->letter};
                pixel->shadow_x = (light.x < 0) - (light.x > 0);
                pixel->shadow_y = (light.y < 0) - (light.y > 0);
                pixel->facing = facing;
                pixel->height = below + height_at(part, middle);
                const bool spot = part->spots.amount > 0
                    && noise_at(&part->spots, shape_grain(&part->shape, middle)) < part->spots.amount;
                memcpy(pixel->own, spot ? part->spot_colors : part->own, sizeof(pixel->own));
                if (part->gradient.steps > 0 && !spot) {
                    color_shades(part->gradient.colors[find_gradient_step(part, x, y)], pixel->own);
                }
                if (part->painted > 0 && !spot) {
                    const Point place = shape_grain(&part->shape, middle);
                    const Color color = painting_color(part->shape.painting, (int)floor(place.x), (int)floor(place.y));
                    color_shades(color, pixel->own);
                    for (int i = 0; part->painted == 1 && i < PALETTE_SHADES; i++) {
                        pixel->own[i] = color;
                    }
                }
                if (spot) {
                    pixel->custom = true;
                    pixel->shine = 0;
                } else if (part->gradient.steps == 0 && part->painted == 0) {
                    pixel->ramp = part->ramp;
                }
                const int steps = count_steps(shaded, pixel);
                // A flat side has the same brightness everywhere, so all of it would become a chessboard.
                const bool mixed = pixel->ramp.mixed > 0 && hypot(facing.x, facing.y) > 0.01;
                const double brightness = shade_brightness(facing, light);
                const int step = mixed    ? ramp_mixed_step(&pixel->ramp, brightness, x, y)
                    : pixel->ramp.used    ? ramp_step(&pixel->ramp, brightness)
                                                  : shade_step(facing, light, steps);
                pixel->step = limit_step(step + patch * palette_step(shaded, pixel), steps);
            }
        }
    }
}

// Every pixel on the way gets a shadow, so that there is no gap next to a thin shape.
static void throw_shadow(ShadedImage *shaded, const ShadedPixel *from, int x, int y)
{
    for (int i = 1; i <= from->shadow; i++) {
        const int place = find_pixel(shaded, x + i * from->shadow_x, y + i * from->shadow_y);
        if (place < 0) {
            return;
        }
        ShadedPixel *pixel = &shaded->pixels[place];
        // Two shadows on the same place are not darker than one.
        if (pixel->filled && !pixel->shadowed) {
            pixel->shadowed = true;
            pixel->step = (int)fmax(pixel->step - palette_step(shaded, pixel), 0);
        }
    }
}

void shaded_cover(ShadedImage *shaded, const ShadedImage *front)
{
    const Area area = front->used;
    double below = 0;
    for (int y = area.top; y < area.bottom; y++) {
        for (int x = area.left; x < area.right; x++) {
            const ShadedPixel *pixel = &front->pixels[y * front->width + x];
            const ShadedPixel *behind = &shaded->pixels[y * shaded->width + x];
            // The line is part of the front, but it would lift a ball as if that were a box.
            if (pixel->filled && !pixel->line && behind->filled) {
                const double gap = find_gap(behind, pixel->crown, pixel->raised);
                below = fmax(below, behind->height + gap - pixel->height);
            }
            if (pixel->filled && (pixel->shadow_x != 0 || pixel->shadow_y != 0)) {
                throw_shadow(shaded, pixel, x, y);
            }
        }
    }
    for (int y = area.top; y < area.bottom; y++) {
        for (int x = area.left; x < area.right; x++) {
            const int i = y * shaded->width + x;
            if (front->pixels[i].filled) {
                shaded->pixels[i] = front->pixels[i];
                shaded->pixels[i].height += below;
                shaded_use(shaded, x, y);
            }
        }
    }
}

static bool is_filled(const ShadedImage *shaded, int x, int y)
{
    const int place = find_pixel(shaded, x, y);
    return place >= 0 && shaded->pixels[place].filled;
}

static bool is_art(const ShadedImage *shaded, int x, int y)
{
    return is_filled(shaded, x, y) && !shaded->pixels[find_pixel(shaded, x, y)].line;
}

static int count_sides(const ShadedImage *shaded, int x, int y)
{
    return is_filled(shaded, x - 1, y) + is_filled(shaded, x + 1, y)
        + is_filled(shaded, x, y - 1) + is_filled(shaded, x, y + 1);
}

static int count_corners(const ShadedImage *shaded, int x, int y)
{
    return is_filled(shaded, x - 1, y - 1) + is_filled(shaded, x + 1, y - 1)
        + is_filled(shaded, x - 1, y + 1) + is_filled(shaded, x + 1, y + 1);
}

// The caller must free the copy with shaded_free.
static bool copy_shaded(ShadedImage *copy, const ShadedImage *shaded)
{
    if (!shaded_create_like(copy, shaded)) {
        return false;
    }
    const Area area = copy->used = shaded->used;
    for (int y = area.top; y < area.bottom; y++) {
        const int first = y * shaded->width + area.left;
        memcpy(&copy->pixels[first], &shaded->pixels[first], (size_t)(area.right - area.left) * sizeof(ShadedPixel));
    }
    return true;
}

bool shaded_clean(ShadedImage *shaded)
{
    // Without a copy, removing one pixel could make the next one look loose.
    ShadedImage before;
    if (!copy_shaded(&before, shaded)) {
        return false;
    }
    for (int y = before.used.top; y < before.used.bottom; y++) {
        for (int x = before.used.left; x < before.used.right; x++) {
            const int i = y * shaded->width + x;
            if (before.pixels[i].filled && !before.pixels[i].letter && count_sides(&before, x, y) == 0
                && count_corners(&before, x, y) <= 1) {
                shaded->pixels[i] = (ShadedPixel){0};
            }
        }
    }
    shaded_free(&before);
    return true;
}

// One pixel more on each side. Where the picture is repeated, that can be on its other side.
static Area find_around(const ShadedImage *shaded)
{
    const Area used = shaded->used;
    const bool all_x = shaded->across && (used.left == 0 || used.right == shaded->width);
    const bool all_y = shaded->down && (used.top == 0 || used.bottom == shaded->height);
    return (Area){all_x || used.left == 0 ? 0 : used.left - 1,
        all_x || used.right == shaded->width ? shaded->width : used.right + 1,
        all_y || used.top == 0 ? 0 : used.top - 1,
        all_y || used.bottom == shaded->height ? shaded->height : used.bottom + 1};
}

bool shaded_outline(ShadedImage *shaded, Color color)
{
    // Without a copy, each new pixel of the line would get a line too.
    ShadedImage before;
    if (!copy_shaded(&before, shaded)) {
        return false;
    }
    const ShadedPixel line = {.filled = true, .own = {color, color, color, color}, .line = true};
    const Area area = find_around(&before);
    for (int y = area.top; y < area.bottom; y++) {
        for (int x = area.left; x < area.right; x++) {
            const ShadedPixel *pixel = &before.pixels[y * shaded->width + x];
            const bool beside = is_art(&before, x - 1, y) || is_art(&before, x + 1, y)
                || is_art(&before, x, y - 1) || is_art(&before, x, y + 1);
            const bool outside = count_sides(&before, x, y) + count_corners(&before, x, y) < 8;
            if (pixel->line ? outside : beside && !pixel->filled) {
                shaded->pixels[y * shaded->width + x] = line;
                shaded_use(shaded, x, y);
            }
        }
    }
    shaded_free(&before);
    return true;
}

// From -1 to 1 becomes 0 to 255.
static uint8_t to_direction(double value)
{
    // A little more than half, or systems would round what faces straight ahead to different numbers.
    return (uint8_t)lround(127.500001 + 127.5 * value);
}

static Color to_normal(Light facing)
{
    const double length = sqrt(facing.x * facing.x + facing.y * facing.y + facing.z * facing.z);
    if (length == 0) {
        return (Color){128, 128, 255, 255};
    }
    // Our y goes down, but in a normal map it goes up.
    return (Color){to_direction(facing.x / length), to_direction(-facing.y / length),
        to_direction(facing.z / length), 255};
}

static Color to_height(double height, int width)
{
    const uint8_t gray = to_channel(255 * height / width);
    return (Color){gray, gray, gray, 255};
}

// How strong and how small the glint of each material is. Only a metal gives it its own color.
static const struct {
    double strength, focus;
    bool metal;
} glints[MATERIAL_COUNT] = {
    [MATERIAL_STEEL] = {1, 0.35, true},
    [MATERIAL_GOLD] = {1, 0.35, true},
    [MATERIAL_GLASS] = {1, 0.45, false},
    [MATERIAL_LEAF] = {0.15, 0.25, false},
};

static Color to_glint(const ShadedPixel *pixel, Color brightest)
{
    double strength = glints[pixel->material].strength, focus = glints[pixel->material].focus;
    bool metal = glints[pixel->material].metal;
    if (pixel->custom) {
        strength = pixel->shine;
        focus = 0.25 + 0.2 * pixel->shine;
        metal = false;
    }
    if (pixel->line || strength == 0) {
        return (Color){0, 0, 0, 255};
    }
    const Color color = metal ? brightest : (Color){255, 255, 255, 255};
    return (Color){to_channel(strength * color.r), to_channel(strength * color.g), to_channel(strength * color.b),
        to_channel(255 * focus)};
}

static Color find_ramp_color(const ShadedImage *shaded, const ShadedPixel *pixel, Drawing drawing)
{
    const Ramp *ramp = &pixel->ramp;
    const int levels = shaded->fine ? FINE_SHADES : PALETTE_SHADES, steps = count_steps(shaded, pixel);
    const int patch = pixel->patch * ramp_jump(ramp);
    const int step = drawing == DRAW_COLORS ? ramp->darks + patch
        : drawing == DRAW_GLINTS            ? steps - 1
        : drawing >= DRAW_STEPS             ? limit_step((int)drawing - DRAW_STEPS, steps) + patch
        : drawing >= DRAW_SHADES            ? ramp_step(ramp, ((int)drawing - DRAW_SHADES + 0.5) / levels) + patch
                                            : pixel->step;
    return ramp->colors[limit_step(step, steps)];
}

static Color to_counts(const ShadedImage *shaded, const ShadedPixel *pixel)
{
    const int base = RAMP_MOST + 1, even = base * base;
    const int counts = pixel->ramp.used ? base * pixel->ramp.darks + pixel->ramp.lights
        : shaded->fine                  ? even
                                        : base * 2 + 1;
    return (Color){255, 255, 255, (uint8_t)(255 - counts - (pixel->ramp.mixed > 0 ? even + 1 : 0))};
}

// All four shades of the palette are among the fine ones, and the color itself is in the lit half.
static Color find_fine_shade(const Color shades[PALETTE_SHADES], int step)
{
    static const double places[FINE_SHADES] = {0, 0.5, 1, 1.5, 2, 2.33, 2.67, 3};
    const int first = (int)places[step];
    const Color a = shades[first], b = shades[first < PALETTE_SHADES - 1 ? first + 1 : first];
    const double part = places[step] - first;
    return (Color){to_channel(a.r + (b.r - a.r) * part), to_channel(a.g + (b.g - a.g) * part),
        to_channel(a.b + (b.b - a.b) * part), 255};
}

void shaded_draw(const ShadedImage *shaded, const Palette *palette, Drawing drawing, Image *image)
{
    for (int i = 0; i < shaded->width * shaded->height; i++) {
        const ShadedPixel *pixel = &shaded->pixels[i];
        // Shade 2 is the color itself.
        const bool fine = shaded->fine && (drawing == DRAW_FINISHED || drawing >= DRAW_SHADES);
        const int steps = shaded->fine ? FINE_SHADES : PALETTE_SHADES;
        const int level = (int)drawing - (drawing >= DRAW_STEPS ? DRAW_STEPS : DRAW_SHADES);
        const int step = drawing == DRAW_COLORS ? 2 + pixel->patch
            : drawing == DRAW_GLINTS            ? PALETTE_SHADES - 1
            : drawing >= DRAW_SHADES
            ? limit_step(limit_step(level, steps) + pixel->patch * palette_step(shaded, pixel), steps)
                                                : pixel->step;
        const Color *shades = pixel->own[0].a > 0 ? pixel->own : palette->colors[pixel->material];
        // For the drawings without colors, a fine step can be too large.
        const Color color = pixel->ramp.used ? find_ramp_color(shaded, pixel, drawing)
            : fine                           ? find_fine_shade(shades, step)
                                             : shades[limit_step(step, PALETTE_SHADES)];
        if (pixel->filled) {
            image_set(image, i % shaded->width, i / shaded->width,
                drawing == DRAW_NORMALS           ? to_normal(pixel->facing)
                    : drawing == DRAW_HEIGHTS     ? to_height(pixel->height, shaded->width)
                    : drawing == DRAW_GLINTS      ? to_glint(pixel, color)
                    : drawing == DRAW_STEP_COUNTS ? to_counts(shaded, pixel)
                    : drawing == DRAW_STEP_WIDTHS
                    ? (Color){255, 255, 255, (uint8_t)(255 - lround(100 * pixel->ramp.mixed))}
                                                  : color);
        }
    }
}

void shaded_color(const ShadedImage *shaded, const Palette *palette, Image *image)
{
    shaded_draw(shaded, palette, DRAW_FINISHED, image);
}
