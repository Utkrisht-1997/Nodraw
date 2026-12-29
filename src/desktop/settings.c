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

static bool show_choice(const char *name, double *value)
{
    static const char *const palettes[] = {"Classic", "Fire"};
    int choice = (int)*value;
    const bool changed = ImGui_ComboChar(name, &choice, palettes, SDL_arraysize(palettes));
    *value = choice;
    return changed;
}

static bool show_slider(const char *label, const char *format, const SettingInfo *info, double end, double *value)
{
    const double high = end > 0 ? end : info->max;
    const double low = SDL_max(info->min, -high);
    float number = (float)*value;
    const bool changed = ImGui_SliderFloatEx(label, &number, (float)low, (float)high, format, 0);
    // A typed number can be outside the slider, but not outside the real limits.
    *value = SDL_clamp((double)number, info->min, info->max);
    return changed;
}

// Settings from 0 to 1 need decimals. The others are pixels or degrees.
static const char *number_format(const SettingInfo *info)
{
    return info->max <= 1 ? "%.2f" : "%.0f";
}

bool show_setting(Graph *graph, int index, int setting)
{
    const NodeKind kind = graph->nodes[index].kind;
    const SettingInfo *info = &node_info(kind)->settings[setting];
    double value = graph->nodes[index].settings[setting];
    char format[64];
    SDL_snprintf(format, sizeof(format), "%s  %s", info->name, number_format(info));
    ImGui_PushIDInt(index * NODE_MAX_SETTINGS + setting);
    const bool moved = kind == NODE_PALETTE ? show_choice("##choice", &value)
                                            : show_slider("##slider", format, info, slider_ends[kind][setting], &value);
    ImGui_PopID();
    return moved && graph_set(graph, index, setting, value);
}

bool show_settings(Graph *graph)
{
    bool changed = false;
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[i];
        const NodeInfo *info = node_info(node->kind);
        if (info->settings[0].name == NULL) {
            continue;
        }
        // Keeps the "Width" of a guard apart from the "Width" of a blade.
        ImGui_PushIDInt(i);
        ImGui_SeparatorText(info->name);
        for (int j = 0; j < NODE_MAX_SETTINGS && info->settings[j].name != NULL; j++) {
            double value = node->settings[j];
            const bool moved = node->kind == NODE_PALETTE
                ? show_choice(info->settings[j].name, &value)
                : show_slider(info->settings[j].name, number_format(&info->settings[j]), &info->settings[j],
                      slider_ends[node->kind][j], &value);
            if (moved && graph_set(graph, i, j, value)) {
                changed = true;
            }
        }
        ImGui_PopID();
    }
    return changed;
}
