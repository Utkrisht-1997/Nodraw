// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"

#include "animation.h"

#include "eyedropper.h"
#include "part.h"
#include "variation.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

// Where sliders end, because 1 to 256 is hard to aim at. 0 means at the real limit.
static const double slider_ends[NODE_KIND_COUNT][NODE_MAX_SETTINGS] = {
    [NODE_RECTANGLE] = {64, 64, 10},
    [NODE_ELLIPSE] = {64, 64, 10},
    [NODE_POLYGON] = {64, 64, 0, 0, 10},
    [NODE_CURVE] = {0, 0, 10, 16, 16},
    [NODE_MOVE] = {32, 32},
    [NODE_ROTATE] = {180, 32, 32},
    [NODE_BEND] = {120, 0, 32, 32},
    [NODE_ROTATE_3D] = {180, 16},
    [NODE_SCALE] = {200, 200, 200},
    [NODE_REPEAT] = {8, 8, 32, 32, 32, 16, 20},
    [NODE_RING] = {16, 32, 180},
    [NODE_AXIS] = {32, 32, 90},
    [NODE_NOISE] = {0, 0, 16, 16, 20},
    [NODE_SHADE] = {0, 0, 0, 16},
    [NODE_OUTPUT] = {64, 64, 0, 16, 24},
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

// The first color is the one that was picked. Others may be made from it.
static Color find_color(const double *settings, int setting)
{
    const int number = (int)settings[settings[setting] < 0 ? 0 : setting];
    Color shades[PALETTE_SHADES];
    color_shades((Color){(Uint8)(number >> 16), (Uint8)(number >> 8), (Uint8)number, 255}, shades);
    static const int places[] = {2, 0, 1, 3};
    return shades[settings[setting] < 0 ? places[setting] : 2];
}

// Without a color in the middle, it is halfway between those at the start and at the end.
static Color find_middle(const double *settings)
{
    const int start = (int)settings[1], end = (int)settings[3];
    const int r = (start >> 16) + (end >> 16), g = (start >> 8 & 255) + (end >> 8 & 255);
    const int b = (start & 255) + (end & 255);
    return (Color){(Uint8)(r / 2), (Uint8)(g / 2), (Uint8)(b / 2), 255};
}

static bool show_color(const SettingInfo *info, Color color, double *value)
{
    // A button that looks like a slider, with the color at its left end.
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    const float height = ImGui_GetFrameHeight();
    ImGui_PushStyleColorImVec4(ImGuiCol_Button, *ImGui_GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui_PushStyleColor(ImGuiCol_Text, ImGui_GetColorU32(*value < 0 ? ImGuiCol_TextDisabled : ImGuiCol_Text));
    char text[16];
    SDL_snprintf(text, sizeof(text), *value < 0 ? "automatic" : "#%02X%02X%02X", color.r, color.g, color.b);
    if (ImGui_ButtonEx(text, (ImVec2){ImGui_CalcItemWidth(), height})) {
        ImGui_OpenPopup("Pick a color", 0);
    }
    ImGui_PopStyleColorEx(2);
    const float inset = height * 0.15f, end = height * 0.85f;
    const ImVec2 from = {corner.x + inset, corner.y + inset}, to = {corner.x + end, corner.y + end};
    ImDrawList *list = ImGui_GetWindowDrawList();
    ImDrawList_AddRectFilledEx(list, from, to, IM_COL32(color.r, color.g, color.b, 255), inset, 0);
    // Without a border, a dark color can't be seen on the dark button.
    ImDrawList_AddRectEx(list, from, to, IM_COL32(150, 150, 165, 255), inset, 1, 0);

    const ImGuiID id = ImGui_GetID("Pick a color");
    if (eyedropper_take(id, value)) {
        return true;
    }
    if (!ImGui_BeginPopup("Pick a color", 0)) {
        return false;
    }
    float parts[] = {color.r / 255.0f, color.g / 255.0f, color.b / 255.0f};
    const ImGuiColorEditFlags look = ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_DisplayHex;
    bool changed = ImGui_ColorPicker3("##picker", parts, look);
    if (changed) {
        *value = SDL_lroundf(parts[0] * 255) * 65536 + SDL_lroundf(parts[1] * 255) * 256 + SDL_lroundf(parts[2] * 255);
    }
    if (ImGui_Button("Pick from the window")) {
        eyedropper_start(id);
        ImGui_CloseCurrentPopup();
    }
    if (info->min < 0 && *value >= 0 && ImGui_Button("Make it from the others again")) {
        *value = -1;
        changed = true;
    }
    if (ImGui_IsKeyPressed(ImGuiKey_Escape)) {
        ImGui_CloseCurrentPopup();
    }
    ImGui_EndPopup();
    return changed;
}

static bool show_slider(const SettingInfo *info, double end, double *value)
{
    const double high = end > 0 ? end : info->max;
    const double low = SDL_max(info->min, -high);
    // Settings from 0 to 1 need decimals. The others are pixels or degrees.
    const char *format = info->percent ? "%.0f%%" : info->max <= 1 ? "%.2f" : "%.0f";
    if (*value == 0 && info->zero != NULL) {
        format = info->zero;
    }
    float number = (float)*value;
    const bool changed = ImGui_SliderFloatEx("##slider", &number, (float)low, (float)high, format, 0);
    // A typed number can be outside the slider, but not outside the real limits.
    *value = SDL_clamp((double)number, info->min, info->max);
    return changed;
}

// The name is in a column at the left. A long one is cut off, but the mouse shows all of it.
static void show_label(const char *name)
{
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    const float width = 0.42f * ImGui_GetContentRegionAvail().x;
    ImGui_AlignTextToFramePadding();
    ImGui_PushClipRect(corner, (ImVec2){corner.x + width, corner.y + 2 * ImGui_GetFrameHeight()}, true);
    ImGui_TextUnformatted(name);
    ImGui_PopClipRect();
    if (ImGui_CalcTextSize(name).x > width) {
        ImGui_SetItemTooltip("%s", name);
    }
    ImGui_SameLineEx(ImGui_GetCursorPosX() + width + 0.4f * ImGui_GetFontSize(), 0);
    ImGui_SetNextItemWidth(-1);
}

bool show_setting(Graph *graph, int index, int setting, bool elsewhere)
{
    const NodeKind kind = graph->nodes[index].kind;
    const SettingInfo *info = &node_info(kind)->settings[setting];
    char name[2 * NODE_NAME_SIZE];
    SDL_snprintf(name, sizeof(name), "%s %s", graph->nodes[index].name, info->name);
    show_label(elsewhere ? name : info->name);
    const double *settings = graph->nodes[index].settings;
    double value = settings[setting];
    // Where its colors begin.
    const int first = kind == NODE_COLORIZE ? 1 : kind == NODE_NOISE ? 5 : 0;
    const bool mixed = kind == NODE_GRADIENT && value < 0;
    const Color color = !info->color ? (Color){0}
        : mixed                      ? find_middle(settings)
                                     : find_color(settings + first, setting - first);
    ImGui_PushIDInt(index * NODE_MAX_SETTINGS + setting);
    // What moves in an animation is red, and what is different in every variation is green.
    const bool keys = key_find(&graph->nodes[index], setting, 0) != NULL;
    ImGui_PushStyleColor(ImGuiCol_FrameBg, keys ? IM_COL32(110, 35, 45, 255)
        : graph->nodes[index].ranges[setting].on                  ? IM_COL32(30, 84, 56, 255)
                                                                  : ImGui_GetColorU32(ImGuiCol_FrameBg));
    if (info->text) {
        const bool typed = ImGui_InputText("##text", graph->nodes[index].text, NODE_TEXT_SIZE, 0);
        ImGui_PopStyleColor();
        ImGui_PopID();
        return typed;
    }
    const bool moved = info->choices != NULL ? show_choice(info, &value)
        : info->color ? show_color(info, color, &value)
                      : show_slider(info, slider_ends[kind][setting], &value);
    if (kind == NODE_ROTATE && setting > 0 && ImGui_IsItemActive()) {
        ImGui_SetTooltip("Turns the pale object, which is at 0 degrees, around the cross");
    }
    if (kind == NODE_BEND && setting > 1 && ImGui_IsItemActive()) {
        ImGui_SetTooltip("Put the cross on the joint of the pale object, which is still straight");
    }
    if (kind == NODE_SHADE && SDL_strcmp(node_info(kind)->settings[setting].name, "Raised") == 0) {
        ImGui_SetItemTooltip("Only for game light: how many pixels further it sticks out");
    }
    if (kind == NODE_COLORIZE && SDL_strcmp(node_info(kind)->settings[setting].name, "Shine") == 0) {
        ImGui_SetItemTooltip("Only for game light: how strongly it glints");
    }
    ImGui_PopStyleColor();
    ImGui_PopID();
    return moved && graph_set(graph, index, setting, value);
}

static bool show_color_end(const char *name, float *value)
{
    const int color = (int)*value;
    float parts[] = {(float)(color / 65536) / 255, (float)(color / 256 % 256) / 255, (float)(color % 256) / 255};
    if (!ImGui_ColorEdit3(name, parts, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
        return false;
    }
    *value = (float)(SDL_lroundf(parts[0] * 255) * 65536 + SDL_lroundf(parts[1] * 255) * 256
        + SDL_lroundf(parts[2] * 255));
    return true;
}

bool show_range(Graph *graph, int index, int setting)
{
    Node *node = &graph->nodes[index];
    const SettingInfo *info = &node_info(node->kind)->settings[setting];
    Range *range = &node->ranges[setting];
    ImGui_PushIDInt(setting);
    bool changed = ImGui_Checkbox(info->name, &range->on);
    if (changed && range->on) {
        *range = variation_suggest(node, setting);
    }
    if (range->on && info->choices != NULL) {
        ImGui_SameLineEx(ImGui_GetFontSize() * 7, -1);
        ImGui_TextDisabled("any of them");
    } else if (range->on && info->color) {
        ImGui_SameLineEx(ImGui_GetFontSize() * 7, -1);
        changed = show_color_end("##from", &range->from) || changed;
        ImGui_SameLine();
        ImGui_TextUnformatted("to");
        ImGui_SameLine();
        changed = show_color_end("##to", &range->to) || changed;
    } else if (range->on) {
        const double end = slider_ends[node->kind][setting];
        const float high = (float)(end > 0 ? end : info->max), low = (float)SDL_max(info->min, -high);
        const char *format = info->percent ? "%.0f%%" : info->max <= 1 ? "%.2f" : "%.0f";
        ImGui_SameLineEx(ImGui_GetFontSize() * 7, -1);
        ImGui_SetNextItemWidth(ImGui_GetFontSize() * 6);
        const bool lower = ImGui_SliderFloatEx("##from", &range->from, low, high, format, ImGuiSliderFlags_AlwaysClamp);
        ImGui_SameLine();
        ImGui_TextUnformatted("to");
        ImGui_SameLine();
        ImGui_SetNextItemWidth(ImGui_GetFontSize() * 6);
        const bool higher = ImGui_SliderFloatEx("##to", &range->to, low, high, format, ImGuiSliderFlags_AlwaysClamp);
        // Only settings from 0 to 1 have decimals. One end pushes the other one.
        range->from = info->max <= 1 ? range->from : SDL_roundf(range->from);
        range->to = info->max <= 1 ? range->to : SDL_roundf(range->to);
        range->from = higher ? SDL_min(range->from, range->to) : range->from;
        range->to = lower ? SDL_max(range->from, range->to) : range->to;
        changed = lower || higher || changed;
    }
    ImGui_PopID();
    return changed;
}

bool show_curve(Graph *graph, int index, float width, float height)
{
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    const float text = ImGui_GetFontSize(), radius = text / 4;
    // The names of both ends have a line of their own below the curve.
    const float left = corner.x + 2 * radius, step = (width - 4 * radius) / (SURFACE_POINTS - 1);
    const float top = corner.y + 2 * radius, bottom = corner.y + height - text - 2 * radius;
    ImDrawList *list = ImGui_GetWindowDrawList();
    ImDrawList_AddRectFilledEx(list, corner, (ImVec2){corner.x + width, corner.y + height},
        ImGui_GetColorU32(ImGuiCol_FrameBg), radius, 0);

    ImVec2 points[SURFACE_POINTS];
    bool changed = false;
    int used = -1;
    ImGui_PushIDInt(index);
    for (int i = 0; i < SURFACE_POINTS; i++) {
        // Every point has a whole column, because the point alone is hard to hit.
        const float from = SDL_max(left + (i - 0.5f) * step, corner.x);
        const float to = SDL_min(left + (i + 0.5f) * step, corner.x + width);
        ImGui_SetCursorScreenPos((ImVec2){from, corner.y});
        ImGui_PushIDInt(i);
        ImGui_InvisibleButton("point", (ImVec2){to - from, height}, 0);
        ImGui_PopID();
        if (ImGui_IsItemActive()) {
            const float percent = 100 * (bottom - ImGui_GetIO()->MousePos.y) / (bottom - top);
            const double before = graph->nodes[index].settings[FIRST_HEIGHT + i];
            const double value = SDL_roundf(SDL_clamp(percent, 0, 100));
            changed = changed || (value != before && graph_set(graph, index, FIRST_HEIGHT + i, value));
        }
        used = ImGui_IsItemActive() || ImGui_IsItemHovered(0) ? i : used;
        const float share = (float)graph->nodes[index].settings[FIRST_HEIGHT + i] / 100;
        points[i] = (ImVec2){left + i * step, bottom - share * (bottom - top)};
    }
    ImGui_PopID();

    ImDrawList_AddPolyline(list, points, SURFACE_POINTS, IM_COL32(110, 160, 235, 255), radius / 2, 0);
    for (int i = 0; i < SURFACE_POINTS; i++) {
        const ImU32 color = i == used ? IM_COL32(255, 255, 255, 255) : IM_COL32(110, 160, 235, 255);
        ImDrawList_AddCircleFilled(list, points[i], i == used ? 1.4f * radius : radius, color, 0);
    }
    const SettingInfo *infos = &node_info(graph->nodes[index].kind)->settings[FIRST_HEIGHT];
    const char *last = infos[SURFACE_POINTS - 1].name;
    const float line = corner.y + height - text - radius / 2;
    const ImU32 dim = ImGui_GetColorU32(ImGuiCol_TextDisabled);
    ImDrawList_AddText(list, (ImVec2){corner.x + radius, line}, dim, infos[0].name);
    ImDrawList_AddText(list, (ImVec2){corner.x + width - radius - ImGui_CalcTextSize(last).x, line}, dim, last);
    if (used >= 0) {
        ImGui_SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui_SetTooltip("%s  %.0f%%", infos[used].name, graph->nodes[index].settings[FIRST_HEIGHT + used]);
    }
    return changed;
}
