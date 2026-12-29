// SPDX-License-Identifier: GPL-3.0-or-later
#include "nodes.h"

#include <stddef.h>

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
        output->object[i] = inputs[i]->part;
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

static const NodeFunction functions[NODE_KIND_COUNT] = {
    [NODE_BLADE] = run_blade,
    [NODE_GUARD] = run_guard,
    [NODE_HANDLE] = run_handle,
    [NODE_POMMEL] = run_pommel,
    [NODE_ASSEMBLE] = run_assemble,
    [NODE_ROTATE] = run_rotate,
};

bool node_run(const Node *node, const Value *const inputs[NODE_MAX_INPUTS], Value *output)
{
    const NodeFunction function = functions[node->kind];
    return function != NULL && function(node->settings, inputs, output);
}
