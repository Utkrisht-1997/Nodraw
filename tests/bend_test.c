// SPDX-License-Identifier: GPL-3.0-or-later
#include "bend.h"
#include "read.h"
#include "run.h"

#include <math.h>
#include <stdio.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static void check_shape(void)
{
    const Shape leg = {.points = {{-2, -10}, {2, -10}, {2, 10}, {-2, 10}}, .count = 4};
    const Joint knee = {{0, 0}, {0, 1}, 90};
    check(joint_is_in(&knee, &leg) && !joint_is_in(&(Joint){{3, 0}, {0, 1}, 90}, &leg), "a knee is inside of the leg");
    const Shape bent = joint_bend(&knee, &leg);
    // Clockwise on the screen, so the foot goes to the left.
    check(shape_contains(&bent, (Point){0, -9}) && shape_contains(&bent, (Point){-9, 0})
            && !shape_contains(&bent, (Point){0, 9}), "the lower half turns, and the upper one stays");
    check(shape_contains(&bent, (Point){1.3, 1.3}) && !shape_contains(&bent, (Point){1.8, 1.8}), "the knee is round");
    bool hole = false;
    for (int degrees = -180; degrees <= 180; degrees += 5) {
        const Shape other = joint_bend(&(Joint){{0, 0}, {0, 1}, degrees}, &leg);
        for (int i = 0; i < 40; i++) {
            const Point point = {i % 4 - 1.5, -i / 4 - 0.5};
            const Point moved = point_rotate((Point){point.x, -point.y}, knee.point, degrees);
            hole = hole || !shape_contains(&other, point) || !shape_contains(&other, moved);
        }
    }
    check(!hole, "no angle makes a hole or takes anything away");

    Shape full = {.count = 0};
    for (int i = 0; i < SHAPE_MAX_POINTS - 1; i++) {
        shape_add(&full, point_rotate((Point){0, -5}, (Point){0, 0}, 360.0 * i / (SHAPE_MAX_POINTS - 1)));
    }
    check(joint_bend(&knee, &full).count <= SHAPE_MAX_POINTS, "a shape without room can bend too");
}

static bool is_drawn(const char *text, int x, int y)
{
    static Graph graph;
    ReadError error;
    Image image;
    if (!graph_read(&graph, text, 0, &error) || !graph_run(&graph, graph_output(&graph), &image)) {
        check(false, "the graph runs");
        return false;
    }
    const bool drawn = image_get(&image, x, y).a > 0;
    image_free(&image);
    return drawn;
}

int main(void)
{
    check_shape();
    // The long sword reaches over the elbow, but the elbow isn't in it.
#define ARM "arm = Rectangle width 4 height 20\nsword = Rectangle width 2 height 24\n" \
            "held = Move sword right 4 down 6\n" \
            "both = Combine arm held\n"
    check(is_drawn(ARM "b = Bend both degrees 90\no = Output b width 64 height 64\n", 14, 36)
            && !is_drawn(ARM "b = Bend both degrees 90\no = Output b width 64 height 64\n", 36, 45),
        "what is held turns as a whole");
    check(is_drawn(ARM "b = Bend both degrees 0\no = Output b width 64 height 64\n", 36, 45),
        "0 degrees change nothing");
    check(is_drawn("r = Rectangle width 4 height 20\nb = Bend r degrees 90 side Above_moves\no = Output b\n", 24, 16),
        "the upper half can turn too");
    check(is_drawn("r = Rectangle width 4 height 20\na = Axis point_down 5\nb = Bend r a degrees 90\n"
            "o = Output b\n", 12, 21),
        "an axis can be the joint");
    return failures == 0 ? 0 : 1;
}
