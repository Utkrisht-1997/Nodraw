// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"
#include "png.h"
#include "sword.h"

#include <math.h>
#include <stdio.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

// True if the edges at this height are half_width away from the middle.
static bool has_half_width(const Shape *shape, double y, double half_width)
{
    const double margin = 0.05;
    return shape_contains(shape, (Point){half_width - margin, y})
        && shape_contains(shape, (Point){margin - half_width, y})
        && !shape_contains(shape, (Point){half_width + margin, y})
        && !shape_contains(shape, (Point){-half_width - margin, y});
}

static const Sword classic = {
    {.length = 26, .width = 5, .tip_length = 6, .taper = 0.1},
    {.width = 11, .thickness = 2}, {.length = 8, .width = 3}, {.size = 5},
};
static const Sword dagger = {
    {.length = 13, .width = 5, .tip_length = 5},
    {.width = 9, .thickness = 2}, {.length = 6, .width = 3}, {.size = 3},
};
static const Sword broadsword = {
    {.length = 24, .width = 9, .tip_length = 6, .taper = 0.2},
    {.width = 17, .thickness = 3}, {.length = 8, .width = 3}, {.size = 5},
};

static void check_parts(void)
{
    const Shape parts[] = {
        blade_shape(classic.blade), guard_shape(classic.guard),
        handle_shape(classic.handle), pommel_shape(classic.pommel),
    };

    check(has_half_width(&parts[0], 3, 1.125), "the tip widens evenly");
    check(has_half_width(&parts[0], 6, 2.25), "the blade is 10% narrower at the tip");
    check(has_half_width(&parts[0], 25.9, 2.5), "the blade is full width at its base");
    check(has_half_width(&parts[1], 1, 5.5), "the guard has the right width");
    check(has_half_width(&parts[2], 7.9, 1.5), "the handle has the right size");
    check(has_half_width(&parts[3], 2.5, 2.5), "the pommel is widest in the middle");
    check(has_half_width(&parts[3], 0.5, 1.5), "the pommel is round");

    const Shape stub = blade_shape((Blade){.length = 4, .width = 4, .tip_length = 9});
    check(has_half_width(&stub, 2, 1), "a tip longer than the blade is shortened");
}

static void check_joined(void)
{
    Shape parts[SWORD_PARTS];
    sword_shapes(classic, parts);

    // 26 + 2 + 8 + 5 = 41, minus an overlap of 0.5, reaches from -20.25 to 20.25.
    bool solid = true;
    for (double y = -20.2; y < 20.25; y += 0.1) {
        int touching = 0;
        for (int i = 0; i < SWORD_PARTS; i++) {
            touching += shape_contains(&parts[i], (Point){0, y});
        }
        solid = solid && touching >= 1;
    }
    check(solid, "the parts join without gaps");
    check(shape_contains(&parts[3], (Point){1.4, 15.8}), "the pommel covers the handle's corner");
    check(!shape_contains(&parts[1], (Point){0, 5.7}), "the guard does not overlap the blade");
    check(has_half_width(&parts[1], 6.5, 5.5), "the guard is below the blade");

    const Shape turned = shape_rotate(parts[0], (Point){0, 0}, 90);
    check(shape_contains(&turned, (Point){20.1, 0}), "turned 90 degrees, the tip points right");
}

// Parts can be joined in ways that no ordinary sword uses.
static void check_any_parts(void)
{
    Part parts[SWORD_PARTS] = {
        blade_part(classic.blade), pommel_part((Pommel){7}),
        handle_part(classic.handle), guard_part((Guard){.width = 7, .thickness = 2}),
    };
    sword_assemble(parts);

    // 26 + 7 + 8 + 2 = 43, minus overlaps of 1.06 and 0.37, reaches from -20.79 to 20.79.
    check(shape_contains(&parts[0].shape, (Point){0, -20.7}), "the tip is at the top");
    check(has_half_width(&parts[3].shape, 20.7, 3.5), "a flat part can be the pommel");
    check(has_half_width(&parts[3].shape, 18.9, 3.5), "and it doesn't overlap the handle");
    check(shape_contains(&parts[1].shape, (Point){-2.45, 5.3}), "a round guard covers the blade's corner");
    check(!shape_contains(&parts[1].shape, (Point){-2.45, 5.1}), "but moves up no further than that");
    check(shape_contains(&parts[1].shape, (Point){1.45, parts[2].shape.points[0].y - 0.01}),
        "the handle reaches into a round guard");
}

// The parts may be tilted, or be objects with several layers.
static void check_any_objects(void)
{
    Part blade = blade_part(classic.blade), handle = handle_part(classic.handle);
    Part guard = {shape_rotate(guard_shape(classic.guard), (Point){0, 1}, 30)};
    Object tilted[SWORD_PARTS] = {{&blade, 1}, {&guard, 1}, {&handle, 1}};
    sword_stack(tilted);
    const double blade_end = blade.shape.points[2].y, handle_top = handle.shape.points[0].y;
    // At its corners, the guard must begin above the end of the blade and end below the top of the handle.
    int covered = 0;
    for (int side = -1; side <= 1; side += 2) {
        bool begins = false, ends = false;
        for (double y = 0; y < 5; y += 0.01) {
            begins = begins || shape_contains(&guard.shape, (Point){side * 2.45, blade_end - y});
            ends = ends || shape_contains(&guard.shape, (Point){side * 1.45, handle_top + y});
        }
        covered += begins + ends;
    }
    check(covered == 4, "no gap opens beside a tilted guard");

    // Two boxes as one object, 4 and 6 high and 1 apart, so 11 in all.
    Part boxes[2] = {guard_part((Guard){5, 4}), guard_part((Guard){5, 6})}, below = guard_part((Guard){5, 3});
    boxes[1].shape = shape_move(boxes[1].shape, 0, 5);
    Object stacked[SWORD_PARTS] = {{boxes, 2}, {NULL, 0}, {&below, 1}};
    sword_stack(stacked);
    check(fabs(boxes[0].shape.points[0].y + 7) < 0.001 && fabs(boxes[1].shape.points[0].y + 2) < 0.001
            && fabs(below.shape.points[0].y - 4) < 0.001,
        "all layers of an object move together");
}

static int count_pixels(const Shape *shape)
{
    int count = 0;
    for (int y = 0; y < 44; y++) {
        for (int x = 0; x < 44; x++) {
            count += shape_contains(shape, (Point){x + 0.5, y + 0.5});
        }
    }
    return count;
}

// Changing the handle must not change how thick the guard or pommel looks.
static void check_steady(double degrees)
{
    int guard = 0;
    bool steady = true;
    for (double length = 6; length <= 10; length += 0.25) {
        Sword sword = classic;
        sword.handle.length = length;
        Part parts[SWORD_PARTS];
        sword_parts(sword, parts);
        sword_place(parts, (Point){22, 22}, degrees);

        const int pixels = count_pixels(&parts[1].shape);
        steady = steady && (guard == 0 || pixels == guard) && count_pixels(&parts[3].shape) == 21;
        guard = pixels;
    }
    printf("At %.0f degrees the guard has %d pixels\n", degrees, guard);
    check(steady, "the guard and pommel keep their size");
}

// These are the numbers of pixels in evenly round circles. Any nub changes them.
static void check_pommels(void)
{
    const int expected[] = {4, 9, 12, 21, 32, 37, 52, 69};
    for (int size = 2; size <= 9; size++) {
        Sword sword = classic;
        sword.pommel.size = size;
        // Short enough to fit in count_pixels at every angle.
        sword.blade.length = 16;
        bool even = true;
        for (int degrees = 0; degrees < 360; degrees += 15) {
            Part parts[SWORD_PARTS];
            sword_parts(sword, parts);
            sword_place(parts, (Point){22, 22}, degrees);
            even = even && count_pixels(&parts[3].shape) == expected[size - 2];
        }
        Part alone = pommel_part(sword.pommel);
        parts_place(&alone, 1, (Point){22, 22}, 0);
        even = even && count_pixels(&alone.shape) == expected[size - 2];
        printf("Size %d, %d pixels: ", size, expected[size - 2]);
        check(even, "the pommel is evenly round at every angle and on its own");
    }
}

int main(void)
{
    check_parts();
    check_joined();
    check_any_parts();
    check_any_objects();
    check_steady(0);
    check_steady(30);
    check_steady(45);
    check_pommels();

    Part right_facing[SWORD_PARTS];
    sword_parts(classic, right_facing);
    sword_place(right_facing, (Point){22, 22}, 90);
    check(shape_contains(&right_facing[0].shape, (Point){38, 22}), "placed at 90 degrees, the blade points right");

    const Sword swords[] = {classic, dagger, broadsword};
    const Color colors[SWORD_PARTS] = {
        {150, 165, 190, 255}, {225, 175, 60, 255}, {130, 80, 50, 255}, {225, 175, 60, 255},
    };
    const int scale = 8;
    Image small, large;
    if (!image_create(&small, 96, 32) || !image_create(&large, 96 * scale, 32 * scale)) {
        return 1;
    }
    for (int i = 0; i < 3; i++) {
        Shape parts[SWORD_PARTS];
        sword_shapes(swords[i], parts);
        for (int j = 0; j < SWORD_PARTS; j++) {
            const Shape turned = shape_rotate(parts[j], (Point){0, 0}, 45);
            const Shape placed = shape_move(turned, 16 + 32 * i, 16);
            draw_shape(&small, &placed, colors[j]);
        }
    }
    for (int y = 0; y < large.height; y++) {
        for (int x = 0; x < large.width; x++) {
            image_set(&large, x, y, image_get(&small, x / scale, y / scale));
        }
    }
    check(png_save(&large, OUTPUT_DIR "/assembled.png"), "saved " OUTPUT_DIR "/assembled.png");

    image_free(&small);
    image_free(&large);
    return failures == 0 ? 0 : 1;
}
