// SPDX-License-Identifier: GPL-3.0-or-later
#include "nodes.h"

#include "outline.h"

#include <string.h>

// These become settings later.
static const Light TOP_LEFT = {-1, -1, 1};
static const Color DARK = {24, 20, 37, 255};

// Every kind of node has a function like this one.
typedef bool (*NodeFunction)(const double *settings, const Value *const *inputs, Value *output);

static bool run_blade(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    output->part = blade_part((Blade){settings[0], settings[1], settings[2], settings[3]});
    return true;
}

static bool run_guard(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    output->part = guard_part((Guard){settings[0], settings[1]});
    return true;
}

static bool run_handle(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    output->part = handle_part((Handle){settings[0], settings[1]});
    return true;
}

static bool run_pommel(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    output->part = pommel_part((Pommel){settings[0]});
    return true;
}

static bool run_assemble(const double *settings, const Value *const *inputs, Value *output)
{
    (void)settings;
    for (int i = 0; i < SWORD_PARTS; i++) {
        // A part without any corners takes no space and draws nothing.
        output->object[i] = inputs[i] != NULL ? inputs[i]->part : (Part){0};
    }
    sword_assemble(output->object);
    return true;
}

static bool run_rotate(const double *settings, const Value *const *inputs, Value *output)
{
    for (int i = 0; i < SWORD_PARTS; i++) {
        output->object[i] = inputs[0]->object[i];
        output->object[i].shape = shape_rotate(output->object[i].shape, (Point){0, 0}, settings[0]);
    }
    return true;
}

static bool run_shade(const double *settings, const Value *const *inputs, Value *output)
{
    const int canvas = (int)settings[0];
    if (!shaded_create(&output->shaded, canvas, canvas)) {
        return false;
    }
    Part parts[SWORD_PARTS];
    memcpy(parts, inputs[0]->object, sizeof(parts));
    sword_place(parts, (Point){canvas / 2.0, canvas / 2.0}, 0);
    for (int i = 0; i < SWORD_PARTS; i++) {
        part_shade(&output->shaded, &parts[i], TOP_LEFT);
    }
    return true;
}

static bool run_palette(const double *settings, const Value *const *inputs, Value *output)
{
    (void)inputs;
    output->palette = settings[0] < 1 ? &PALETTE_CLASSIC : &PALETTE_FIRE;
    return true;
}

static bool run_color(const double *settings, const Value *const *inputs, Value *output)
{
    (void)settings;
    const ShadedImage *shaded = &inputs[0]->shaded;
    if (!image_create(&output->image, shaded->width, shaded->height)) {
        return false;
    }
    shaded_color(shaded, inputs[1] != NULL ? inputs[1]->palette : &PALETTE_CLASSIC, &output->image);
    // Not in Outline: art without an outline needs this too.
    return loose_pixels_remove(&output->image);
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
    return run_output(settings, inputs, output) && outline_add(&output->image, DARK);
}

static const NodeFunction functions[NODE_KIND_COUNT] = {
    [NODE_BLADE] = run_blade,
    [NODE_GUARD] = run_guard,
    [NODE_HANDLE] = run_handle,
    [NODE_POMMEL] = run_pommel,
    [NODE_ASSEMBLE] = run_assemble,
    [NODE_ROTATE] = run_rotate,
    [NODE_SHADE] = run_shade,
    [NODE_PALETTE] = run_palette,
    [NODE_COLOR] = run_color,
    [NODE_OUTLINE] = run_outline,
    [NODE_OUTPUT] = run_output,
};

bool node_run(const Node *node, const Value *const inputs[NODE_MAX_INPUTS], Value *output)
{
    return functions[node->kind](node->settings, inputs, output);
}

void value_free(NodeKind kind, Value *value)
{
    if (node_info(kind)->output == VALUE_SHADED) {
        shaded_free(&value->shaded);
    } else if (node_info(kind)->output == VALUE_IMAGE) {
        image_free(&value->image);
    }
}
