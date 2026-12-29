// SPDX-License-Identifier: GPL-3.0-or-later
#include "nodes.h"

#include <math.h>
#include <stdio.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static bool same_part(const Part *a, const Part *b)
{
    bool same = a->material == b->material && a->surface.kind == b->surface.kind
        && a->surface.size == b->surface.size && a->shape.count == b->shape.count;
    for (int i = 0; same && i < a->shape.count; i++) {
        same = fabs(a->shape.points[i].x - b->shape.points[i].x) < 1e-9
            && fabs(a->shape.points[i].y - b->shape.points[i].y) < 1e-9;
    }
    return same;
}

int main(void)
{
    // Unlike the start values, no two settings of a node are the same here.
    const Sword sword = {{24, 9, 6, 0.2}, {17, 3}, {7, 4}, {6}};
    const Node nodes[SWORD_PARTS] = {
        {NODE_BLADE, .settings = {24, 9, 6, 0.2}}, {NODE_GUARD, .settings = {17, 3}},
        {NODE_HANDLE, .settings = {7, 4}}, {NODE_POMMEL, .settings = {6}},
    };
    Value values[SWORD_PARTS];
    const Value *inputs[NODE_MAX_INPUTS] = {0};
    bool ran = true;
    for (int i = 0; i < SWORD_PARTS; i++) {
        ran = ran && node_run(&nodes[i], inputs, &values[i]);
    }
    check(ran, "the four part nodes run");
    for (int i = 0; i < SWORD_PARTS; i++) {
        inputs[i] = &values[i];
    }

    Part joined[SWORD_PARTS];
    sword_parts(sword, joined);
    Value assembled, turned;
    ran = node_run(&(Node){NODE_ASSEMBLE}, inputs, &assembled);
    for (int i = 0; i < SWORD_PARTS; i++) {
        printf("Part %d: ", i + 1);
        check(ran && same_part(&assembled.object[i], &joined[i]), "same as without nodes");
    }

    const Value *object[NODE_MAX_INPUTS] = {&assembled};
    ran = node_run(&(Node){NODE_ROTATE, .settings = {30}}, object, &turned);
    for (int i = 0; i < SWORD_PARTS; i++) {
        joined[i].shape = shape_rotate(joined[i].shape, (Point){0, 0}, 30);
        ran = ran && same_part(&turned.object[i], &joined[i]);
    }
    check(ran, "Rotate turns every part");
    const Point tip = turned.object[0].shape.points[0];
    printf("Turned 30 degrees, the tip is at (%.1f, %.1f)\n", tip.x, tip.y);
    check(tip.x > 0 && tip.y < 0, "the tip points to the top right");

    check(!node_run(&(Node){NODE_OUTLINE}, object, &turned), "Outline can't run yet");
    return failures == 0 ? 0 : 1;
}
