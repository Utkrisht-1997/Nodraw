// SPDX-License-Identifier: GPL-3.0-or-later
#include "nodes.h"
#include "png.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The object that most tests use has this many layers.
#define SHAPES 4

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static Part box_part(double width, double height, Surface surface, Material material)
{
    const double x = width / 2, y = height / 2;
    return (Part){{{{-x, -y}, {x, -y}, {x, y}, {-x, y}}, 4}, surface, material};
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

// Does the same steps as the nodes, one by one.
static bool draw_without_nodes(const Part object[SHAPES], const Palette *palette, Image *image)
{
    Part parts[SHAPES];
    memcpy(parts, object, sizeof(parts));
    parts_place(parts, SHAPES, (Point){20, 20});
    ShadedImage shaded;
    bool drawn = shaded_create(&shaded, 40, 40);
    for (int i = 0; i < SHAPES; i++) {
        part_shade(&shaded, &parts[i], (Light){-1, -1, 1});
    }
    drawn = image_create(image, 40, 40) && drawn && shaded_clean(&shaded)
        && shaded_outline(&shaded, (Color){24, 20, 37, 255});
    shaded_color(&shaded, palette, image);
    shaded_free(&shaded);
    return drawn;
}

static void check_picture(const Value *object, double choice, const Palette *expected_palette, const char *path)
{
    const Node dark = {NODE_OUTLINE, .settings = {0x181425}};
    const Node colorize = {NODE_COLORIZE, .settings = {choice}};
    Value colored = {0}, outlined = {0};
    Image drawn = {0};
    const bool ran = node_run(&colorize, (const Value *[NODE_MAX_INPUTS]){object}, &colored)
        && node_run(&dark, (const Value *[NODE_MAX_INPUTS]){&colored}, &outlined)
        && object_draw(&outlined.object, (Canvas){40, 40}, DRAW_FINISHED, &drawn);
    check(ran, "Colorize and Outline run");
    if (!ran) {
        return;
    }

    Image expected;
    check(draw_without_nodes(object->object.layers, expected_palette, &expected)
            && drawn.width == 40 && drawn.height == 40
            && memcmp(drawn.pixels, expected.pixels, 40 * 40 * sizeof(Color)) == 0,
        "every pixel is the same as without nodes");
    check(colored.object.count == SHAPES && outlined.object.count == SHAPES + 1,
        "Outline leaves its input as it was");
    check(png_save(&drawn, path), path);

    image_free(&expected);
    image_free(&drawn);
    value_free(NODE_COLORIZE, &colored);
    value_free(NODE_OUTLINE, &outlined);
}

// Twenty balls in a row.
static void check_many_layers(void)
{
    enum { COUNT = 20 };
    Part balls[COUNT + 1] = {0};
    Value ball = {0};
    if (!node_run(&(Node){NODE_ELLIPSE, .settings = {4, 4}}, (const Value *[NODE_MAX_INPUTS]){0}, &ball)) {
        failures++;
        return;
    }
    for (int i = 0; i < COUNT; i++) {
        balls[i] = ball.object.layers[0];
        balls[i].shape = shape_move(balls[i].shape, 5 * i - 47.5, 0);
    }
    value_free(NODE_ELLIPSE, &ball);
    Value row = {0};
    ShadedImage shaded = {0};
    const bool ran = object_create(&row.object, balls, COUNT + 1)
        && object_shade(&row.object, (Canvas){100, 100}, &shaded);
    int filled = 0;
    for (int i = 0; ran && i < 100 * 100; i++) {
        filled += shaded.pixels[i].filled;
    }
    check(ran && row.object.count == COUNT, "a part without corners is left out");
    check(filled == COUNT * 12, "an object can have twenty layers");
    value_free(NODE_COMBINE, &row);
    shaded_free(&shaded);
}

static void check_own_color(void)
{
    Part part = box_part(11, 2, (Surface){SURFACE_BEVEL, 1}, MATERIAL_GOLD);
    const Value object = {.object = {&part, 1}};
    Value colored = {0}, golden = {0};
    // Pink, with a green of its own as the brightest shade.
    const Node pink = {NODE_COLORIZE, .settings = {2, 0xF08CB4, -1, -1, 0x00FF10, 0, 2, 1}};
    bool ran = node_run(&pink, (const Value *[NODE_MAX_INPUTS]){&object}, &colored);
    Color expected[PALETTE_SHADES];
    color_shades((Color){240, 140, 180, 255}, expected);
    expected[3] = (Color){0, 255, 16, 255};
    check(ran && memcmp(colored.object.layers[0].own, expected, sizeof(expected)) == 0,
        "three shades follow the color, and one is chosen");

    const Node gold = {NODE_MATERIAL, .settings = {2, 0, 4}};
    ran = ran && node_run(&gold, (const Value *[NODE_MAX_INPUTS]){&colored}, &golden);
    check(ran && golden.object.layers[0].own[0].a == 0, "a material after it replaces the color");
    value_free(NODE_MATERIAL, &golden);

    const Node own = {NODE_MATERIAL,
        .settings = {MATERIAL_CUSTOM, 3, 6, [MATERIAL_COLORS] = 0xF08CB4, -1, -1, 0x00FF10, 50, 2, 1}};
    ran = ran && node_run(&own, (const Value *[NODE_MAX_INPUTS]){&object}, &golden);
    const Part *made = &golden.object.layers[0];
    check(ran && memcmp(made->own, expected, sizeof(expected)) == 0 && made->shine == 0.5
            && made->surface.kind == SURFACE_ROUND, "a custom material has the same colors, and a surface too");
    value_free(NODE_COLORIZE, &colored);
    value_free(NODE_MATERIAL, &golden);
}

// Plain ignores the other shades and the light. Only the outline has another color.
static void check_plain_color(void)
{
    Part part = box_part(11, 9, (Surface){SURFACE_ROUND, 4}, MATERIAL_GOLD);
    const Value object = {.object = {&part, 1}};
    Value plain = {0}, lined = {0};
    const Node colorize = {NODE_COLORIZE, .settings = {3, 0xFF0000, 0x00FF10, -1, 0x00FF10}};
    const Node outline = {NODE_OUTLINE, .settings = {0x181425}};
    Image image = {0};
    const bool ran = node_run(&colorize, (const Value *[NODE_MAX_INPUTS]){&object}, &plain)
        && node_run(&outline, (const Value *[NODE_MAX_INPUTS]){&plain}, &lined)
        && object_draw(&lined.object, (Canvas){16, 16}, DRAW_FINISHED, &image);
    int red = 0, dark = 0, empty = 0;
    for (int i = 0; ran && i < 16 * 16; i++) {
        const Color found = image.pixels[i];
        red += memcmp(&found, &(Color){255, 0, 0, 255}, sizeof(found)) == 0;
        dark += memcmp(&found, &(Color){24, 20, 37, 255}, sizeof(found)) == 0;
        empty += found.a == 0;
    }
    check(red == 11 * 9 && dark == 2 * 11 + 2 * 9 && empty == 16 * 16 - red - dark,
        "a plain color is the same everywhere, inside of an outline");
    image_free(&image);
    value_free(NODE_COLORIZE, &plain);
    value_free(NODE_OUTLINE, &lined);
}

static const Color DARK = {24, 20, 37, 255}, RED = {255, 0, 0, 255};

static bool is_color(const Image *image, int x, int y, Color color)
{
    const Color found = image_get(image, x, y);
    return memcmp(&found, &color, sizeof(Color)) == 0;
}

// A small rectangle with a red line lies on a large one. Then everything gets a dark line.
static void check_lines(void)
{
    const Shape large = {{{-10, -4}, {4, -4}, {4, 4}, {-10, 4}}, 4}, small = {{{-2, -2}, {8, -2}, {8, 2}, {-2, 2}}, 4};
    const Part parts[] = {{.shape = large}, {.around = 1}, {.shape = small}, {.around = 0},
        {.around = 2, .line = RED}, {.around = 5, .line = DARK}};
    Object object = {0};
    Image image = {0};
    // The third line goes around nothing, so it is left out.
    bool right = object_create(&object, parts, 6) && object.count == 5 && object.layers[3].around == 1
        && object.layers[4].around == 4 && object_draw(&object, (Canvas){32, 32}, DRAW_FINISHED, &image);
    check(right, "lines go around fewer layers if one is left out");
    check(is_color(&image, 13, 16, RED) && is_color(&image, 17, 13, RED), "a line lies on what is behind it");
    check(is_color(&image, 24, 16, DARK) && is_color(&image, 5, 16, DARK), "the last line is at the outside");
    check(image_get(&image, 25, 16).a == 0 && !is_color(&image, 12, 16, RED), "every line is one pixel thin");
    image_free(&image);

    object.layers[2].hidden = true;
    right = object_draw(&object, (Canvas){32, 32}, DRAW_FINISHED, &image) && !is_color(&image, 13, 16, RED)
        && image_get(&image, 24, 16).a == 0;
    check(right, "a hidden layer has no line");
    image_free(&image);
    object_free(&object);
}

// Every material must get brighter from shade to shade, or the shading looks wrong.
static void check_shades(void)
{
    const Palette *const palettes[] = {&PALETTE_CLASSIC, &PALETTE_FIRE};
    bool brighter = true;
    for (int i = 0; i < 2 * MATERIAL_COUNT; i++) {
        const Color *shades = palettes[i % 2]->colors[i / 2];
        int last = 0;
        for (int j = 0; j < PALETTE_SHADES; j++) {
            const int brightness = 2 * shades[j].r + 5 * shades[j].g + shades[j].b;
            brighter = brighter && brightness > last && shades[j].a == 255;
            last = brightness;
        }
    }
    check(brighter, "every material has four shades that get brighter");
    check(node_info(NODE_MATERIAL)->settings[0].max == MATERIAL_COUNT + 1
            && MATERIAL_CUSTOM == MATERIAL_COUNT + 1, "every material can be chosen, and Custom");
}

// Puts four copies of an object below each other, then four copies of the result, and so on.
static void check_nested(void)
{
    Value object = {0};
    bool ran = node_run(&(Node){NODE_RECTANGLE, .settings = {4, 1}}, (const Value *[NODE_MAX_INPUTS]){0}, &object);
    Node combine = {NODE_COMBINE};
    for (int i = 1; i < 4; i++) {
        combine.attached[i] = (Attachment){SIDE_BELOW, i - 1, 0};
    }
    int levels = 0;
    while (ran && levels < 10) {
        Value larger = {0};
        const Value *const four[NODE_MAX_INPUTS] = {&object, &object, &object, &object};
        ran = node_run(&combine, four, &larger);
        if (ran && levels == 1) {
            const Part *layers = larger.object.layers;
            const double distance = layers[15].shape.points[0].y - layers[0].shape.points[0].y;
            check(larger.object.count == 16 && fabs(distance - 15) < 0.001,
                "a combined object can be a part of another one");
        }
        value_free(NODE_COMBINE, &object);
        object = larger;
        levels += ran;
    }
    check(levels == 5, "more than 1024 layers are refused");
    value_free(NODE_COMBINE, &object);
}

static void check_add_shades(void)
{
    static Graph graph;
    Node *node = &graph.nodes[graph_add(&graph, NODE_COLORIZE)];
    double *colors = node->settings + COLORIZE_COLORS;
    graph_add_shade(node, false);
    check(colors[RAMP_DARKS] == 3 && colors[RAMP_LIGHTS] == 1 && colors[RAMP_DARK_3] == -1, "a shade can be added");
    colors[RAMP_DARK_1] = 0x300000;
    colors[RAMP_DARK_3] = 0x100000;
    node->keys[0] = (Key){COLORIZE_COLORS + RAMP_DARK_2, 1, KEY_EVEN, 5, 0};
    node->keys[1] = (Key){COLORIZE_COLORS + RAMP_DARK_3, 2, KEY_EVEN, 7, 0};
    node->key_count = 2;
    graph_remove_shade(node, -2);
    check(colors[RAMP_DARKS] == 2 && colors[RAMP_DARK_1] == 0x300000 && colors[RAMP_DARK_2] == 0x100000
            && colors[RAMP_DARK_3] == -1, "without the second one, the third takes its place");
    check(node->key_count == 1 && node->keys[0].setting == COLORIZE_COLORS + RAMP_DARK_2 && node->keys[0].value == 7,
        "its animation moves with it");
    graph_add_shade(node, false);
    check(colors[RAMP_DARK_3] >= 0 && colors[RAMP_DARK_3] < 0x100000, "next to a chosen shade, a new one is darker");
    for (int i = 0; i < 20; i++) {
        graph_add_shade(node, true);
    }
    check(colors[RAMP_LIGHTS] == RAMP_MOST, "there are never more than eight");
    graph_remove_shade(node, RAMP_MOST);
    check(colors[RAMP_LIGHTS] == RAMP_MOST - 1 && colors[RAMP_DARKS] == 3, "and the last one can go too");
}

// A file from before this setting means round, but the same shape can be flat.
static void check_shape_surface(void)
{
    const NodeKind kinds[] = {NODE_RECTANGLE, NODE_ELLIPSE, NODE_POLYGON, NODE_CURVE};
    for (int i = 0; i < 4; i++) {
        static Graph graph;
        graph.count = 0;
        Node *node = &graph.nodes[graph_add(&graph, kinds[i])];
        Value round = {0}, flat = {0};
        bool made = node_run(node, (const Value *[NODE_MAX_INPUTS]){NULL}, &round);
        node->settings[graph_shape_surface(kinds[i])] = SHAPE_FLAT;
        made = node_run(node, (const Value *[NODE_MAX_INPUTS]){NULL}, &flat) && made;
        check(made && round.object.layers[0].surface.kind == SURFACE_ROUND
                && flat.object.layers[0].surface.kind == SURFACE_FLAT, "a shape is round or flat");
        value_free(kinds[i], &round);
        value_free(kinds[i], &flat);
    }
}

// Tries every choice on two different layers. Choice 0 must keep what they had.
static void check_materials(void)
{
    Part parts[2] = {box_part(5, 20, (Surface){SURFACE_RIDGE, 0}, MATERIAL_STEEL),
        box_part(11, 2, (Surface){SURFACE_BEVEL, 1}, MATERIAL_GOLD)};
    const Value object = {.object = {parts, 2}};
    const Material materials[] = {MATERIAL_STEEL, MATERIAL_GOLD, MATERIAL_LEATHER, MATERIAL_WOOD,
        MATERIAL_STONE, MATERIAL_GLASS, MATERIAL_CLOTH, MATERIAL_LEAF};
    const SurfaceKind surfaces[] = {SURFACE_FLAT, SURFACE_RIDGE, SURFACE_ROUND, SURFACE_BEVEL};
    for (int choice = 0; choice < 9 * 5; choice++) {
        const int material = choice % 9, surface = choice / 9;
        Value changed = {0};
        bool same = node_run(&(Node){NODE_MATERIAL, .settings = {material, surface, 6}},
            (const Value *[NODE_MAX_INPUTS]){&object}, &changed);
        for (int i = 0; same && i < 2; i++) {
            Part expected = parts[i];
            expected.material = material > 0 ? materials[material - 1] : parts[i].material;
            expected.surface = surface > 0 ? (Surface){surfaces[surface - 1], 6} : parts[i].surface;
            same = same_part(&changed.object.layers[i], &expected);
        }
        const NodeInfo *info = node_info(NODE_MATERIAL);
        printf("%s, %s: ", info->settings[0].choices[material], info->settings[1].choices[surface]);
        check(same, "both layers are right");
        value_free(NODE_MATERIAL, &changed);
    }
}

// The curve ends at its size, or in the middle of the shape if that is closer to the edge.
static void check_custom_surface(void)
{
    Value shape = {0}, turned = {0};
    bool right = node_run(&(Node){NODE_RECTANGLE, .settings = {20, 6}}, (const Value *[NODE_MAX_INPUTS]){0}, &shape)
        && node_run(&(Node){NODE_ROTATE, .settings = {30}}, (const Value *[NODE_MAX_INPUTS]){&shape}, &turned);
    for (int size = 1; right && size < 8; size++) {
        const Node custom = {NODE_MATERIAL, .settings = {0, SURFACE_OWN + 1, size, 0, 40, 100, 20}};
        Value changed = {0};
        right = node_run(&custom, (const Value *[NODE_MAX_INPUTS]){&turned}, &changed);
        const Surface surface = right ? changed.object.layers[0].surface : (Surface){0};
        right = right && surface.kind == SURFACE_OWN && fabs(surface.size - fmin(size, 3)) < 0.3
            && surface.heights[0] == 0 && surface.heights[1] == 0.4 && surface.heights[3] == 0.2;
        value_free(NODE_MATERIAL, &changed);
    }
    check(right, "a custom surface has its heights, and ends in the middle at most");
    value_free(NODE_RECTANGLE, &shape);
    value_free(NODE_ROTATE, &turned);
}

// Moving must not change any pixel, only its place.
static void check_move(const Value *object)
{
    ShadedImage before = {0};
    bool same = object_shade(&object->object, (Canvas){96, 96}, &before);
    for (int right = -9; same && right <= 9; right += 3) {
        const int down = 5 - right;
        const Node move = {NODE_MOVE, .settings = {right, down}};
        Value moved = {0};
        ShadedImage after = {0};
        same = node_run(&move, (const Value *[NODE_MAX_INPUTS]){object}, &moved)
            && object_shade(&moved.object, (Canvas){96, 96}, &after);
        int filled = 0;
        for (int i = 0; same && i < 64 * 64; i++) {
            const int x = i % 64 + 16, y = i / 64 + 16;
            const ShadedPixel a = before.pixels[y * 96 + x];
            const ShadedPixel b = after.pixels[(y + down) * 96 + x + right];
            same = a.filled == b.filled && a.material == b.material && a.step == b.step;
            filled += a.filled;
        }
        same = same && filled > 0;
        value_free(NODE_MOVE, &moved);
        shaded_free(&after);
    }
    shaded_free(&before);
    check(same, "Move keeps every pixel");
}

// The shades differ, because the light stays where it is.
static void check_mirror(const Value *object)
{
    ShadedImage before = {0};
    bool same = object_shade(&object->object, (Canvas){64, 64}, &before);
    for (int direction = 0; direction < 2; direction++) {
        const Node mirror = {NODE_MIRROR, .settings = {direction}};
        Value mirrored = {0};
        ShadedImage after = {0};
        same = same && node_run(&mirror, (const Value *[NODE_MAX_INPUTS]){object}, &mirrored)
            && object_shade(&mirrored.object, (Canvas){64, 64}, &after);
        int filled = 0;
        for (int i = 0; same && i < 64 * 64; i++) {
            const int x = i % 64, y = i / 64;
            const ShadedPixel a = before.pixels[i];
            const ShadedPixel b = after.pixels[direction == 0 ? y * 64 + 63 - x : (63 - y) * 64 + x];
            same = a.filled == b.filled && a.material == b.material;
            filled += a.filled;
        }
        same = same && filled > 0;
        value_free(NODE_MIRROR, &mirrored);
        shaded_free(&after);
    }
    shaded_free(&before);
    check(same, "Mirror puts every pixel on the other side");
}

// Both sides of a rectangle must get narrower in the same way, until nothing is left at the end.
static void check_taper(NodeKind kind, int end)
{
    bool even = true, narrower = true;
    for (int i = 0; i < 20 * 11 * 3; i++) {
        const int size = i % 20 + 1, amount = i / 20 % 11 * 10, length = i / 220 * 40 + 20;
        const Node shape = {kind, .settings = {end < 2 ? size : 26, end < 2 ? 26 : size}};
        const Node taper = {NODE_TAPER, .settings = {amount, length, end}};
        Value values[2] = {0};
        ShadedImage shaded = {0};
        const bool ran = node_run(&shape, (const Value *[NODE_MAX_INPUTS]){0}, &values[0])
            && node_run(&taper, (const Value *[NODE_MAX_INPUTS]){&values[0]}, &values[1])
            && object_shade(&values[1].object, (Canvas){32, 32}, &shaded);
        int counts[32] = {0};
        for (int j = 0; ran && j < 32 * 32; j++) {
            // Across goes from side to side, along starts at the narrow end.
            const int across = j % 32, row = j / 32, along = end % 2 == 0 ? row : 31 - row;
            const int other = 31 + size % 2 - across;
            const ShadedPixel *pixels = shaded.pixels;
            const bool filled = end < 2 ? pixels[along * 32 + across].filled : pixels[across * 32 + along].filled;
            const bool opposite = other < 32
                && (end < 2 ? pixels[along * 32 + other].filled : pixels[other * 32 + along].filled);
            even = even && filled == opposite;
            counts[row] += filled;
        }
        even = even && ran;
        narrower = narrower && counts[28] == size && (amount < 100 || length < 100 || counts[3] <= 1)
            && (amount > 0 || counts[3] == size);
        value_free(kind, &values[0]);
        value_free(NODE_TAPER, &values[1]);
        shaded_free(&shaded);
    }
    printf("Taper, end %d: ", end);
    check(even, "even in every size");
    printf("Taper, end %d: ", end);
    check(narrower, "only the chosen end gets narrower");
}

// A scaled shape must be the same as one that had this size from the start.
static void check_scale(void)
{
    bool same = true;
    for (int kind = NODE_RECTANGLE; kind <= NODE_POLYGON; kind++) {
        // Size 150, width 200 and height 50 make it 3 times wider and 0.75 times higher.
        const Node small = {(NodeKind)kind, .settings = {4, 12, 6, 0.5}};
        const Node large = {(NodeKind)kind, .settings = {12, 9, 6, 0.5}};
        const Node scale = {NODE_SCALE, .settings = {150, 200, 50}};
        Value values[3] = {0};
        same = same && node_run(&small, (const Value *[NODE_MAX_INPUTS]){0}, &values[0])
            && node_run(&large, (const Value *[NODE_MAX_INPUTS]){0}, &values[1])
            && node_run(&scale, (const Value *[NODE_MAX_INPUTS]){&values[0]}, &values[2]);
        if (same) {
            const Part *expected = &values[1].object.layers[0], *scaled = &values[2].object.layers[0];
            same = scaled->shape.count == expected->shape.count
                && fabs(scaled->surface.size - expected->surface.size) < 0.05;
            for (int i = 0; same && i < expected->shape.count; i++) {
                const Point a = scaled->shape.points[i], b = expected->shape.points[i];
                same = fabs(a.x - b.x) < 0.05 && fabs(a.y - b.y) < 0.05;
            }
        }
        for (int i = 0; i < 3; i++) {
            value_free((NodeKind)kind, &values[i]);
        }
    }
    check(same, "Scale makes the same shape as a larger setting");
}

// In every size, both halves must look the same, and a rectangle must fill all pixels that aren't in its hole.
// With an odd number of corners, the top and the bottom are different.
static void check_basic_shape(NodeKind kind, int corners, double star, int thickness)
{
    bool even = true;
    for (int size = 0; size < 20 * 20; size++) {
        const int width = size % 20 + 1, height = size / 20 + 1;
        Value values[2] = {0};
        ShadedImage shaded = {0};
        Node shape = {kind, .settings = {width, height, corners, star}};
        shape.settings[kind == NODE_POLYGON ? 4 : 2] = thickness;
        const int empty = thickness == 0 ? 0 : (int)(fmax(0, width - 2 * thickness) * fmax(0, height - 2 * thickness));
        const bool ran = node_run(&shape, (const Value *[NODE_MAX_INPUTS]){0}, &values[0])
            && node_run(&(Node){NODE_COMBINE}, (const Value *[NODE_MAX_INPUTS]){&values[0]}, &values[1])
            && object_shade(&values[1].object, (Canvas){32, 32}, &shaded);
        // An odd size has its middle on pixel 16, an even one between 15 and 16.
        const int last_x = 31 + width % 2, last_y = 31 + height % 2;
        int filled = 0;
        const ShadedPixel *pixels = shaded.pixels;
        for (int i = 0; ran && i < 32 * 32; i++) {
            const int x = i % 32, y = i / 32;
            if (pixels[i].filled) {
                filled++;
                even = even && x > 0 && y > 0 && pixels[y * 32 + last_x - x].filled
                    && (corners % 2 == 1 || pixels[(last_y - y) * 32 + x].filled);
            }
        }
        // The smallest stars are too thin for any pixel.
        const bool tiny_star = star > 0 && height <= 4 && width <= 6;
        even = even && ran && (filled > 0 || tiny_star) && (kind != NODE_RECTANGLE || filled == width * height - empty);
        value_free(kind, &values[0]);
        value_free(NODE_COMBINE, &values[1]);
        shaded_free(&shaded);
    }
    printf("%s, %d corners, star %.1f, thickness %d: ", node_info(kind)->name, corners, star, thickness);
    check(even, "even in every size");
}

// A ball must be brightest on the side that the light comes from.
// Sides are in the order of run_rectangle: top, right, bottom, left.
static bool joins(const Part *layer, bool top, bool right, bool bottom, bool left)
{
    const bool *joined = layer->shape.joined;
    return joined[0] == top && joined[1] == right && joined[2] == bottom && joined[3] == left;
}

// Attaches a wide and a narrow rectangle to each other.
static void check_joined(void)
{
    Value stick = {0}, plate = {0}, both = {0}, cross = {0};
    const Value *none[NODE_MAX_INPUTS] = {NULL};
    bool ran = node_run(&(Node){NODE_RECTANGLE, .settings = {4, 4}}, none, &stick)
        && node_run(&(Node){NODE_RECTANGLE, .settings = {12, 12}}, none, &plate);
    const Value *two[NODE_MAX_INPUTS] = {&plate, &stick};
    const struct { Side side; double distance; bool top, right, bottom, left; } cases[] = {
        {SIDE_BELOW, 0, true, false, false, false}, {SIDE_ABOVE, 0, false, false, true, false},
        {SIDE_LEFT, 0, false, true, false, false}, {SIDE_RIGHT, 0, false, false, false, true},
        {SIDE_BELOW, 1, false, false, false, false}, {SIDE_BELOW, -1, true, false, false, false},
        {SIDE_MIDDLE, 0, false, false, false, false},
    };
    bool right = ran;
    for (size_t i = 0; ran && i < sizeof(cases) / sizeof(cases[0]); i++) {
        Node combine = {NODE_COMBINE};
        combine.attached[1] = (Attachment){cases[i].side, 0, cases[i].distance};
        ran = node_run(&combine, two, &both);
        right = right && ran && joins(&both.object.layers[0], false, false, false, false)
            && joins(&both.object.layers[1], cases[i].top, cases[i].right, cases[i].bottom, cases[i].left);
        value_free(NODE_COMBINE, &both);
    }
    check(right, "only the side that ends inside the other object is joined");

    // The small one has a plate on every side, so no edge is left.
    const Value *five[NODE_MAX_INPUTS] = {&stick, &plate, &plate, &plate, &plate};
    Node combine = {NODE_COMBINE};
    for (int i = 1; i < 5; i++) {
        combine.attached[i] = (Attachment){(Side)(SIDE_ABOVE + i - 1), 0, 0};
    }
    ran = ran && node_run(&combine, five, &cross) && joins(&cross.object.layers[0], true, true, true, true);
    const double height = ran
        ? surface_height((Surface){SURFACE_RIDGE, 0}, &cross.object.layers[0].shape, (Point){0.5, 0.5}) : -1;
    check(height == 0, "a ridge without any edge is flat");
    value_free(NODE_COMBINE, &cross);
    value_free(NODE_RECTANGLE, &plate);
    value_free(NODE_RECTANGLE, &stick);
}

static void check_light(void)
{
    const int sides[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}};
    Value ball = {0};
    bool right = node_run(&(Node){NODE_ELLIPSE, .settings = {17, 17}}, (const Value *[NODE_MAX_INPUTS]){0}, &ball);
    for (int i = 0; right && i < 9; i++) {
        ShadedImage shaded = {0};
        ball.object.layers[0].light = i;
        right = object_shade(&ball.object, (Canvas){17, 17}, &shaded);
        for (int j = 0; right && j < 4; j++) {
            const int from_middle = 5 * sides[j][1] * 17 + 5 * sides[j][0];
            const ShadedPixel *middle = &shaded.pixels[8 * 17 + 8];
            const int brighter = middle[from_middle].step - middle[-from_middle].step;
            // Light from the front or from across is the same on both sides.
            const bool same = i == 8 || i % 4 == (j + 2) % 4;
            right = i == j ? brighter > 0 : i == j + 4 ? brighter < 0 : !same || brighter == 0;
        }
        shaded_free(&shaded);
    }
    value_free(NODE_ELLIPSE, &ball);
    check(right, "light can come from every side");
}

int main(void)
{
    const Node nodes[SHAPES] = {
        {NODE_RECTANGLE, .settings = {17, 3}}, {NODE_RECTANGLE, .settings = {5, 14}},
        {NODE_POLYGON, .settings = {8, 11, 5, 0.3}}, {NODE_ELLIPSE, .settings = {6, 9}},
    };
    Value values[SHAPES] = {0};
    const Value *inputs[NODE_MAX_INPUTS] = {0};
    bool ran = true;
    for (int i = 0; i < SHAPES; i++) {
        ran = ran && node_run(&nodes[i], (const Value *[NODE_MAX_INPUTS]){0}, &values[i]);
        inputs[i] = &values[i];
    }
    const Node combine = {NODE_COMBINE, .attached = {{0}, {SIDE_ABOVE, 0, 0}, {SIDE_BELOW, 0, 0}, {SIDE_LEFT, 0, 0}}};
    Value combined = {0}, turned = {0};
    ran = ran && node_run(&combine, inputs, &combined) && combined.object.count == SHAPES;
    check(ran, "four shapes can be combined");

    const Value *object[NODE_MAX_INPUTS] = {&combined};
    ran = ran && node_run(&(Node){NODE_ROTATE, .settings = {45}}, object, &turned);
    for (int i = 0; ran && i < SHAPES; i++) {
        Part expected = combined.object.layers[i];
        expected.shape = shape_rotate(expected.shape, (Point){0, 0}, 45);
        ran = same_part(&turned.object.layers[i], &expected);
    }
    check(ran, "Rotate turns every part");
    if (!ran) {
        return 1;
    }
    const Point top = turned.object.layers[1].shape.points[0];
    check(top.x > 0 && top.y < 0, "what was at the top points to the top right");

    check_move(&combined);
    check_move(&turned);
    check_mirror(&turned);
    check_scale();
    for (int end = 0; end < 4; end++) {
        check_taper(NODE_RECTANGLE, end);
    }
    check_many_layers();
    check_add_shades();
    check_shape_surface();
    check_materials();
    check_custom_surface();
    check_nested();
    check_shades();
    check_own_color();
    check_plain_color();
    check_lines();
    check_basic_shape(NODE_RECTANGLE, 4, 0, 0);
    check_basic_shape(NODE_RECTANGLE, 4, 0, 1);
    check_basic_shape(NODE_RECTANGLE, 4, 0, 4);
    check_basic_shape(NODE_ELLIPSE, 4, 0, 2);
    check_basic_shape(NODE_POLYGON, 5, 0, 3);
    check_basic_shape(NODE_ELLIPSE, 4, 0, 0);
    for (int corners = 3; corners <= 12; corners++) {
        check_basic_shape(NODE_POLYGON, corners, 0, 0);
        check_basic_shape(NODE_POLYGON, corners, 0.5, 0);
    }
    check_picture(&turned, 0, &PALETTE_CLASSIC, OUTPUT_DIR "/nodes_classic.png");
    check_picture(&turned, 1, &PALETTE_FIRE, OUTPUT_DIR "/nodes_fire.png");
    for (int i = 0; i < SHAPES; i++) {
        value_free(nodes[i].kind, &values[i]);
    }
    value_free(NODE_COMBINE, &combined);
    value_free(NODE_ROTATE, &turned);
    check_joined();
    check_light();
    return failures == 0 ? 0 : 1;
}
