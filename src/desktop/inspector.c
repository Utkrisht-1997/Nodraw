// SPDX-License-Identifier: GPL-3.0-or-later
#include "inspector.h"

#include "ramp.h"
#include "settings.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

// A row with a shade, and a button that removes it. The color itself stays.
static bool show_shade(Graph *graph, int index, int shade)
{
    const int setting = graph_first_shade(graph->nodes[index].kind) + ramp_setting(shade);
    ImGui_TableNextRow();
    ImGui_TableNextColumn();
    bool changed = show_setting(graph, index, setting, false);
    ImGui_TableNextColumn();
    ImGui_PushIDInt(shade);
    if (shade != 0 && ImGui_ButtonEx("x", (ImVec2){-1, 0})) {
        graph_remove_shade(&graph->nodes[index], shade);
        changed = true;
    }
    if (shade != 0) {
        ImGui_SetItemTooltip("Removes this shade");
    }
    ImGui_PopID();
    return changed;
}

static bool show_add_shade(Node *node, bool light)
{
    const double count = node->settings[graph_first_shade(node->kind) + (light ? RAMP_LIGHTS : RAMP_DARKS)];
    ImGui_BeginDisabled(count >= RAMP_MOST);
    const bool clicked = ImGui_ButtonEx(light ? "+ Light shade" : "+ Dark shade", (ImVec2){-1, 0});
    ImGui_EndDisabled();
    if (clicked) {
        graph_add_shade(node, light);
    }
    return clicked;
}

bool show_shades(Graph *graph, int index)
{
    Node *node = &graph->nodes[index];
    const int first = graph_first_shade(node->kind);
    bool changed = show_add_shade(node, true);
    if (ImGui_BeginTable("shades", 2, 0)) {
        ImGui_TableSetupColumnEx("shade", ImGuiTableColumnFlags_WidthStretch, 0, 0);
        ImGui_TableSetupColumnEx("remove", ImGuiTableColumnFlags_WidthFixed, ImGui_GetFrameHeight(), 0);
        for (int i = (int)node->settings[first + RAMP_LIGHTS]; i >= -(int)node->settings[first + RAMP_DARKS]; i--) {
            changed = show_shade(graph, index, i) || changed;
        }
        ImGui_EndTable();
    }
    changed = show_add_shade(node, false) || changed;
    return show_setting(graph, index, first + RAMP_SHINE, false) || changed;
}

bool show_settings(Graph *graph, int index)
{
    bool changed = false;
    const int first = graph_first_shade(graph->nodes[index].kind);
    const bool shades = has_own_shades(&graph->nodes[index]);
    const bool material = graph->nodes[index].kind == NODE_MATERIAL;
    for (int i = 0; i < NODE_MAX_SETTINGS; i++) {
        if (setting_is_showable(&graph->nodes[index], i) && !(shades && i >= first)) {
            changed = show_setting(graph, index, i, false) || changed;
        }
        // The colors of a material come before its surface.
        changed = (i == 0 && shades && show_shades(graph, index)) || changed;
        for (int j = RAMP_EDGES; i == 0 && shades && j <= RAMP_WIDTH; j++) {
            if (setting_is_used(&graph->nodes[index], first + j)) {
                changed = show_setting(graph, index, first + j, false) || changed;
            }
        }
    }
    // It comes after the settings of an animation, which are not always there.
    const int levels = 6;
    if (graph->nodes[index].kind == NODE_OUTPUT && setting_count(&graph->nodes[index]) <= levels) {
        changed = show_setting(graph, index, levels, false) || changed;
    }
    // The curve takes the place of all the heights.
    if (material && setting_is_used(&graph->nodes[index], FIRST_HEIGHT)) {
        const float width = ImGui_GetContentRegionAvail().x;
        changed = show_curve(graph, index, width, SDL_min(width, 12 * ImGui_GetFontSize())) || changed;
    }
    return changed;
}

static bool show_own(Editor *editor, Graph *graph, int index)
{
    const Node before = graph->nodes[index];
    if (!show_settings(graph, index)) {
        return false;
    }
    editor_changed(editor, graph, index, &before);
    return true;
}

// Returns how many settings there are.
static int show_inner(Editor *editor, Graph *graph, int index, bool *changed)
{
    int count = 0, inner, setting;
    for (; find_shown(graph, index, count, &inner, &setting); count++) {
        const Node before = graph->nodes[inner];
        if (show_setting(graph, inner, setting, true)) {
            editor_changed(editor, graph, inner, &before);
            *changed = true;
        }
    }
    return count;
}

bool inspector_show(Editor *editor, Graph *graph)
{
    const int index = editor->selected;
    if (index == NO_NODE) {
        ImGui_PushStyleColor(ImGuiCol_Text, ImGui_GetColorU32(ImGuiCol_TextDisabled));
        ImGui_TextWrapped("Click on a node to see its settings.");
        ImGui_PopStyleColor();
        return false;
    }
    const Node *node = &graph->nodes[index];
    ImGui_PushFontFloat(NULL, 1.25f * ImGui_GetFontSize());
    ImGui_TextUnformatted(node->name);
    ImGui_PopFont();
    ImGui_TextDisabled("%s", node_info(node->kind)->name);
    ImGui_Separator();

    bool changed = false;
    int count = setting_count(node);
    if (node->kind == NODE_GROUP) {
        count = show_inner(editor, graph, index, &changed);
    } else {
        changed = show_own(editor, graph, index);
    }
    if (count == 0) {
        ImGui_TextWrapped("%s", node->kind != NODE_GROUP ? "It has no settings."
                : "Double-click on it to look inside. There, right-click on a node and choose "
                  "Show outside, to have its settings here too.");
    }
    return changed;
}
