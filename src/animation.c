// SPDX-License-Identifier: GPL-3.0-or-later
#include "animation.h"

#include <math.h>
#include <string.h>

Timing animation_timing(const Graph *graph)
{
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].kind == NODE_OUTPUT) {
            const double *settings = graph->nodes[i].settings;
            const bool states = settings[2] == KIND_PANEL;
            const int frames = states && settings[3] > MAX_STATES ? MAX_STATES
                : settings[2] == KIND_FONT ? 1 : (int)settings[3];
            return (Timing){frames, settings[4], settings[5] == 0, states};
        }
    }
    return (Timing){1, 1, true, false};
}

bool key_set(Node *node, Key key)
{
    // They are in order, first by setting and then by frame.
    int place = 0;
    while (place < node->key_count && (node->keys[place].setting < key.setting
        || (node->keys[place].setting == key.setting && node->keys[place].frame < key.frame))) {
        place++;
    }
    const Key *old = &node->keys[place];
    if (place == node->key_count || old->setting != key.setting || old->frame != key.frame) {
        if (node->key_count >= NODE_MAX_KEYS) {
            return false;
        }
        memmove(&node->keys[place + 1], old, (size_t)(node->key_count - place) * sizeof(Key));
        node->key_count++;
    }
    node->keys[place] = key;
    return true;
}

const Key *key_find(const Node *node, int setting, int frame)
{
    const Key *found = NULL;
    for (int i = 0; i < node->key_count; i++) {
        const Key *key = &node->keys[i];
        if (key->setting == setting && (found == NULL || key->frame <= frame)) {
            found = key;
        }
    }
    return found;
}

static Key make_key(const Node *node, int setting, int frame)
{
    const Point place = setting >= KEY_POINT ? node->points[setting - KEY_POINT].place : (Point){0, 0};
    const double value = setting >= KEY_POINT ? place.x : setting == OWN_EYE ? node->hidden : node->settings[setting];
    return (Key){(short)setting, (short)frame, KEY_SMOOTH, (float)value, (float)place.y};
}

static bool record_node(Node *node, const Node *before, int frame, bool all)
{
    bool room = true;
    const int points = node->point_count == before->point_count ? node->point_count : 0;
    for (int i = 0; i <= OWN_EYE + points; i++) {
        const int setting = i <= OWN_EYE ? i : KEY_POINT + i - OWN_EYE - 1;
        const Key *near = key_find(node, setting, frame);
        Key key = make_key(node, setting, frame);
        const Key old = make_key(before, setting, 0);
        const bool changed = key.value != old.value || key.second != old.second;
        if (!changed || (near == NULL && (!all || frame == 0))) {
            continue;
        }
        if (near != NULL) {
            // A new one between two others goes on in the same way.
            key.way = near->way;
        } else if (node->key_count <= NODE_MAX_KEYS - 2) {
            key_set(node, old);
        } else {
            room = false;
            continue;
        }
        room = key_set(node, key) && room;
    }
    return room;
}

bool animation_record(Graph *graph, const Graph *before, int frame, bool all)
{
    bool room = true;
    // If a node came or went, no setting has changed, and all others may have new places.
    for (int i = 0; i < graph->count && graph->count == before->count; i++) {
        Node *node = &graph->nodes[i];
        if (node->kind == before->nodes[i].kind && node->kind != NODE_OUTPUT) {
            room = record_node(node, &before->nodes[i], frame, all) && room;
        }
    }
    return room;
}

// The key this many places after or before another one. If the animation repeats, the first comes after the last.
static Key get_key(const Key *keys, int count, int index, Timing timing)
{
    if (!timing.repeats) {
        return keys[index < 0 ? 0 : index >= count ? count - 1 : index];
    }
    const int round = (int)floor((double)index / count);
    Key key = keys[index - round * count];
    key.frame = (short)(key.frame + round * timing.frames);
    return key;
}

// How fast the value changes at the second of three keys. At a highest or lowest value it stands still for a moment, so
// that it never goes too far.
static double find_slope(double before, double here, double after, double time_before, double time_after)
{
    if ((here - before) * (after - here) <= 0 || time_before <= 0 || time_after <= 0) {
        return 0;
    }
    const double first = (here - before) / time_before, second = (after - here) / time_after;
    // More than three times the smaller one could go too far.
    const double least = fmin(fabs(first), fabs(second)) * 3, middle = (after - before) / (time_before + time_after);
    return copysign(fmin(fabs(middle), least), middle);
}

// Goes from one value to the next with these slopes. Along is from 0 to 1.
static double bend(double from, double to, double slope_from, double slope_to, double along)
{
    const double a = along * along * (3 - 2 * along), b = along * (1 - along) * (1 - along);
    const double c = along * along * (along - 1);
    return from + (to - from) * a + slope_from * b + slope_to * c;
}

// The keys of one setting, which has at least one. Second is for the y of a point.
static double find_value(const Key *keys, int count, Timing timing, int frame, bool second, bool jumps)
{
    int index = -1;
    while (index + 1 < count && keys[index + 1].frame <= frame) {
        index++;
    }
    if (timing.states) {
        const Key *own = index >= 0 && keys[index].frame == frame ? &keys[index] : keys;
        return second ? own->second : own->value;
    }
    const Key from = get_key(keys, count, index, timing), to = get_key(keys, count, index + 1, timing);
    const double time = to.frame - from.frame, a = second ? from.second : from.value, b = second ? to.second : to.value;
    if (time <= 0 || jumps || from.way == KEY_JUMP) {
        return a;
    }
    const double along = (frame - from.frame) / time;
    if (from.way == KEY_EVEN) {
        return a + (b - a) * along;
    }
    const Key before = get_key(keys, count, index - 1, timing);
    const Key after = get_key(keys, count, index + 2, timing);
    const double earlier = second ? before.second : before.value, later = second ? after.second : after.value;
    const double slope_from = find_slope(earlier, a, b, from.frame - before.frame, time);
    const double slope_to = find_slope(a, b, later, time, after.frame - to.frame);
    return bend(a, b, slope_from * time, slope_to * time, along);
}

// Red, green and blue each go their own way.
static double find_color(const Key *keys, int count, Timing timing, int frame)
{
    double color = 0;
    for (int shift = 16; shift >= 0; shift -= 8) {
        Key parts[NODE_MAX_KEYS];
        for (int i = 0; i < count; i++) {
            parts[i] = keys[i];
            parts[i].value = (float)((int)keys[i].value >> shift & 255);
        }
        color = color * 256 + round(find_value(parts, count, timing, frame, false, false));
    }
    return color;
}

static void show_keys(Node *node, const Key *keys, int count, Timing timing, int frame)
{
    const int setting = keys[0].setting;
    if (setting >= KEY_POINT) {
        Point *place = &node->points[setting - KEY_POINT].place;
        *place = (Point){find_value(keys, count, timing, frame, false, false),
            find_value(keys, count, timing, frame, true, false)};
        return;
    }
    if (setting == OWN_EYE) {
        node->hidden = find_value(keys, count, timing, frame, false, true) != 0;
        return;
    }
    const SettingInfo *info = &node_info(node->kind)->settings[setting];
    bool jumps = info->choices != NULL || info->painting;
    for (int i = 0; i < count; i++) {
        // Nodraw makes this color itself, so there is nothing in between.
        jumps = jumps || keys[i].value < info->min || (info->color && keys[i].value < 0);
    }
    node->settings[setting] = info->color && !jumps ? find_color(keys, count, timing, frame)
                                                    : find_value(keys, count, timing, frame, false, jumps);
}

void animation_show(Graph *graph, Timing timing, int frame)
{
    for (int i = 0; i < graph->count; i++) {
        Node *node = &graph->nodes[i];
        for (int first = 0, end = 0; first < node->key_count; first = end) {
            while (end < node->key_count && node->keys[end].setting == node->keys[first].setting) {
                end++;
            }
            // If there were more frames before, later keys wait there until there are again.
            int count = end - first;
            while (count > 1 && node->keys[first + count - 1].frame >= timing.frames) {
                count--;
            }
            show_keys(node, &node->keys[first], count, timing, frame);
        }
    }
}

static bool is_meant(const Graph *graph, int node, int index)
{
    while (node != NO_NODE && node != index) {
        node = graph->nodes[node].group;
    }
    return node == index;
}

int animation_get_way(const Graph *graph, int index, int frame)
{
    int way = -1;
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[i];
        for (int j = 0; j < node->key_count && is_meant(graph, i, index); j++) {
            if (node->keys[j].frame == frame && way != -1 && way != node->keys[j].way) {
                return -1;
            }
            way = node->keys[j].frame == frame ? node->keys[j].way : way;
        }
    }
    return way;
}

void animation_set_way(Graph *graph, int index, int frame, KeyWay way)
{
    for (int i = 0; i < graph->count; i++) {
        Node *node = &graph->nodes[i];
        for (int j = 0; j < node->key_count && is_meant(graph, i, index); j++) {
            node->keys[j].way = (short)(node->keys[j].frame == frame ? (int)way : node->keys[j].way);
        }
    }
}

bool animation_has_keys(const Graph *graph, int index, int frame)
{
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[i];
        for (int j = 0; j < node->key_count && is_meant(graph, i, index); j++) {
            if (node->keys[j].frame == frame) {
                return true;
            }
        }
    }
    return false;
}

bool animation_copy(Graph *graph, int index, Timing timing, int from, int to)
{
    bool room = true;
    animation_show(graph, timing, from);
    for (int i = 0; i < graph->count; i++) {
        Node *node = &graph->nodes[i];
        const Node old = *node;
        for (int j = 0; j < old.key_count && is_meant(graph, i, index); j++) {
            const int setting = old.keys[j].setting;
            if (j == 0 || setting != old.keys[j - 1].setting) {
                Key key = make_key(node, setting, to);
                key.way = key_find(&old, setting, from)->way;
                room = key_set(node, key) && room;
            }
        }
    }
    return room;
}

void animation_remove(Graph *graph, int index, int frame)
{
    for (int i = 0; i < graph->count; i++) {
        Node *node = &graph->nodes[i];
        const Node old = *node;
        node->key_count = is_meant(graph, i, index) ? 0 : old.key_count;
        for (int j = 0; j < old.key_count && is_meant(graph, i, index); j++) {
            const Key *key = &old.keys[j];
            int left = 0;
            for (int k = 0; k < old.key_count; k++) {
                left += old.keys[k].setting == key->setting && old.keys[k].frame != frame;
            }
            if (frame >= 0 && key->frame != frame && left > 1) {
                node->keys[node->key_count++] = *key;
            } else if (frame >= 0 && key->frame != frame) {
                show_keys(node, key, 1, (Timing){1, 1, false, false}, 0);
            }
        }
    }
}
