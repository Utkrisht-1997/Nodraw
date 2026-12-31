// SPDX-License-Identifier: GPL-3.0-or-later
#include "panel.h"

#include "animation.h"

#include <stdio.h>
#include <string.h>

// All states of a panel in one picture.
typedef struct {
    const Image *image;
    Sheet sheet;
    int states, width, height;
} States;

static Color get(const States *states, int state, int x, int y)
{
    return image_get(states->image, state % states->sheet.columns * states->width + x,
        state / states->sheet.columns * states->height + y);
}

// Along is a column if sideways is true, or else a row.
static bool is_empty(const States *states, bool sideways, int along)
{
    for (int i = 0; i < states->states * (sideways ? states->height : states->width); i++) {
        const int across = i / states->states;
        if (get(states, i % states->states, sideways ? along : across, sideways ? across : along).a > 0) {
            return false;
        }
    }
    return true;
}

static bool is_same(const States *states, bool sideways, int a, int b)
{
    for (int i = 0; i < states->states * (sideways ? states->height : states->width); i++) {
        const int across = i / states->states, state = i % states->states;
        const Color one = get(states, state, sideways ? a : across, sideways ? across : a);
        const Color other = get(states, state, sideways ? b : across, sideways ? across : b);
        if (memcmp(&one, &other, sizeof(Color)) != 0) {
            return false;
        }
    }
    return true;
}

static void find_side(const States *states, bool sideways, int *start, int *size, int *before, int *after)
{
    int from = 0, to = (sideways ? states->width : states->height) - 1;
    while (from <= to && is_empty(states, sideways, from)) {
        from++;
    }
    while (to > from && is_empty(states, sideways, to)) {
        to--;
    }
    if (from > to) {
        return;
    }
    const int middle = (from + to) / 2;
    int first = middle, last = middle;
    while (first > from && is_same(states, sideways, first - 1, middle)) {
        first--;
    }
    while (last < to && is_same(states, sideways, last + 1, middle)) {
        last++;
    }
    *start = from;
    *size = to - from + 1;
    *before = first - from;
    *after = to - last;
}

Panel panel_find(const Image *image, Sheet sheet, int states, int width, int height)
{
    const States all = {image, sheet, states, width, height};
    Panel panel = {0};
    find_side(&all, true, &panel.left, &panel.width, &panel.margin_left, &panel.margin_right);
    find_side(&all, false, &panel.top, &panel.height, &panel.margin_top, &panel.margin_bottom);
    return panel;
}

static int write_style(Panel panel, int left, int top, char *text, size_t size)
{
    return snprintf(text, size, "texture = ExtResource(\"picture\")\n"
        "texture_margin_left = %d.0\ntexture_margin_top = %d.0\ntexture_margin_right = %d.0\n"
        "texture_margin_bottom = %d.0\nregion_rect = Rect2(%d, %d, %d, %d)\n", panel.margin_left, panel.margin_top,
        panel.margin_right, panel.margin_bottom, left + panel.left, top + panel.top, panel.width, panel.height);
}

int panel_write(Panel panel, Sheet sheet, int states, int width, int height, const char *picture, char *text,
    size_t size)
{
    static const char *const names[MAX_STATES] = {"normal", "hover", "pressed", "disabled"};
    char styles[MAX_STATES * 400] = "", uses[MAX_STATES * 80] = "", style[320];
    if (states == 1) {
        write_style(panel, 0, 0, style, sizeof(style));
        return snprintf(text, size, "[gd_resource type=\"StyleBoxTexture\" format=3]\n\n"
            "[ext_resource type=\"Texture2D\" path=\"%s\" id=\"picture\"]\n\n[resource]\n%s", picture, style);
    }
    for (int i = 0, a = 0, b = 0; i < MAX_STATES; i++) {
        // What wasn't drawn looks like the first one.
        const int state = i < states ? i : 0;
        write_style(panel, state % sheet.columns * width, state / sheet.columns * height, style, sizeof(style));
        a += snprintf(styles + a, sizeof(styles) - (size_t)a, "[sub_resource type=\"StyleBoxTexture\" id=\"%s\"]\n%s\n",
            names[i], style);
        b += snprintf(uses + b, sizeof(uses) - (size_t)b, "Button/styles/%s = SubResource(\"%s\")\n", names[i],
            names[i]);
    }
    return snprintf(text, size, "[gd_resource type=\"Theme\" format=3]\n\n"
        "[ext_resource type=\"Texture2D\" path=\"%s\" id=\"picture\"]\n\n%s"
        "[sub_resource type=\"StyleBoxEmpty\" id=\"focus\"]\n\n"
        "[resource]\n%sButton/styles/focus = SubResource(\"focus\")\n", picture, styles, uses);
}
