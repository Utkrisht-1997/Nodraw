// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

// Where sliders end, because 1 to 256 is hard to aim at. 0 means at the real limit.
static const double slider_ends[NODE_KIND_COUNT][NODE_MAX_SETTINGS] = {
    [NODE_BLADE] = {40, 16, 24},
    [NODE_GUARD] = {32, 8},
    [NODE_HANDLE] = {24, 8},
    [NODE_POMMEL] = {16},
    [NODE_ROTATE] = {180},
    [NODE_SHADE] = {64},
};

static bool show_choice(const SettingInfo *info, double *value)
{
    int choice = (int)*value;
    const int count = (int)info->max + 1;
    // The last number makes room for all of them. Otherwise only eight are visible.
    const bool changed = ImGui_ComboCharEx("##choice", &choice, info->choices, count, count);
    *value = choice;
    return changed;
}

static bool show_slider(const SettingInfo *info, double end, double *value)
{
    const double high = end > 0 ? end : info->max;
    const double low = SDL_max(info->min, -high);
    // Settings from 0 to 1 need decimals. The others are pixels or degrees.
    char format[64];
    SDL_snprintf(format, sizeof(format), "%s  %s", info->name, info->max <= 1 ? "%.2f" : "%.0f");
    float number = (float)*value;
    const bool changed = ImGui_SliderFloatEx("##slider", &number, (float)low, (float)high, format, 0);
    // A typed number can be outside the slider, but not outside the real limits.
    *value = SDL_clamp((double)number, info->min, info->max);
    return changed;
}

bool show_setting(Graph *graph, int index, int setting)
{
    const NodeKind kind = graph->nodes[index].kind;
    const SettingInfo *info = &node_info(kind)->settings[setting];
    double value = graph->nodes[index].settings[setting];
    ImGui_PushIDInt(index * NODE_MAX_SETTINGS + setting);
    const bool moved = info->choices != NULL ? show_choice(info, &value)
                                             : show_slider(info, slider_ends[kind][setting], &value);
    ImGui_PopID();
    return moved && graph_set(graph, index, setting, value);
}
