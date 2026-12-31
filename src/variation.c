// SPDX-License-Identifier: GPL-3.0-or-later
#include "variation.h"

#include "animation.h"
#include "seed.h"

#include <ctype.h>
#include <math.h>

bool variation_is_possible(NodeKind kind, int setting)
{
    const SettingInfo *info = &node_info(kind)->settings[setting];
    return kind != NODE_OUTPUT && kind != NODE_GROUP && info->name != NULL && !info->text && !info->painting;
}

static double limit(double value, const SettingInfo *info)
{
    return fmin(fmax(value, info->min), info->max);
}

// Goes from one color to another one. Share is from 0 to 1.
static double mix_color(double from, double to, double share)
{
    double color = 0;
    for (int part = 65536; part > 0; part /= 256) {
        const double a = fmod(floor(from / part), 256), b = fmod(floor(to / part), 256);
        color += floor(a + (b - a) * share + 0.5) * part;
    }
    return color;
}

Range variation_suggest(const Node *node, int setting)
{
    const SettingInfo *info = &node_info(node->kind)->settings[setting];
    const double value = node->settings[setting];
    if (info->choices != NULL) {
        // Not Custom, because its color doesn't come from the user yet.
        const bool material = node->kind == NODE_MATERIAL && setting == 0;
        return (Range){true, (float)info->min, material ? MATERIAL_CUSTOM - 1 : (float)info->max};
    }
    if (info->color) {
        const double color = fmax(value, 0);
        return (Range){true, (float)color, (float)mix_color(color, 0xFFFFFF, 0.5)};
    }
    // Settings from 0 to 1 need decimals. A small one still needs something to choose from.
    const bool whole = info->max > 1;
    const double step = whole ? fmax(ceil(fabs(value) / 4), 2) : 0.2;
    return (Range){true, (float)limit(value - step, info), (float)limit(value + step, info)};
}

// The name as it would be in a file, so that a file with ranges gives the same picture everywhere.
static int plain_name(const char *name, char plain[NODE_NAME_SIZE])
{
    int length = 0;
    for (; name[length] != '\0' && length < NODE_NAME_SIZE; length++) {
        const char letter = name[length];
        plain[length] = letter == ' ' ? '_' : (char)tolower((unsigned char)letter);
    }
    return length;
}

void variation_apply(Graph *graph, uint32_t seed)
{
    for (int i = 0; i < graph->count; i++) {
        Node *node = &graph->nodes[i];
        char name[NODE_NAME_SIZE];
        const int length = plain_name(node->name, name);
        for (int j = 0; j < NODE_MAX_SETTINGS; j++) {
            const Range range = node->ranges[j];
            if (!range.on || key_find(node, j, 0) != NULL) {
                continue;
            }
            // Then a copy of a box is no longer like its original.
            node->own[j] = true;
            const bool color = node_info(node->kind)->settings[j].color;
            // A color between two others isn't just any number between theirs.
            node->settings[j] = color
                ? mix_color(range.from, range.to, seed_pick(seed, name, length, j, 0, 1000) / 1000)
                : seed_pick(seed, name, length, j, range.from, range.to);
        }
    }
}

bool variation_exists(const Graph *graph)
{
    for (int i = 0; i < graph->count * NODE_MAX_SETTINGS; i++) {
        if (graph->nodes[i / NODE_MAX_SETTINGS].ranges[i % NODE_MAX_SETTINGS].on) {
            return true;
        }
    }
    return false;
}
