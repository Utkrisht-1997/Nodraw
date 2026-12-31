// SPDX-License-Identifier: GPL-3.0-or-later
#include "inspector.h"

#include "settings.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

static bool show_own(Editor *editor, Graph *graph, int index)
{
    const Node before = graph->nodes[index];
    bool changed = false;
    for (int i = 0; i < count_showable(&graph->nodes[index]); i++) {
        changed = show_setting(graph, index, i, false) || changed;
    }
    // It comes after the settings of an animation, which are not always there.
    const int shades = 6;
    if (graph->nodes[index].kind == NODE_OUTPUT && count_showable(&graph->nodes[index]) <= shades) {
        changed = show_setting(graph, index, shades, false) || changed;
    }
    // The curve takes the place of all the heights.
    if (setting_count(&graph->nodes[index]) > count_showable(&graph->nodes[index])) {
        const float width = ImGui_GetContentRegionAvail().x;
        changed = show_curve(graph, index, width, SDL_min(width, 12 * ImGui_GetFontSize())) || changed;
    }
    if (changed) {
        editor_changed(editor, graph, index, &before);
    }
    return changed;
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
