// SPDX-License-Identifier: GPL-3.0-or-later
#include "timeline.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

static bool has_key(const Graph *graph, int selected, int frame)
{
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[i];
        for (int j = 0; (selected == NO_NODE || i == selected) && j < node->key_count; j++) {
            if (node->keys[j].frame == frame) {
                return true;
            }
        }
    }
    return false;
}

bool timeline_show(const Graph *graph, int selected, int frames, int shown, int *frame)
{
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    const float width = ImGui_GetContentRegionAvail().x, height = ImGui_GetFrameHeight() * 1.2f;
    const float size = width / (float)frames, gap = SDL_min(2, size / 6), mark = SDL_min(size, height) * 0.22f;
    ImDrawList *list = ImGui_GetWindowDrawList();
    ImGui_InvisibleButton("frames", (ImVec2){width, height}, 0);
    const int under = SDL_clamp((int)((ImGui_GetIO()->MousePos.x - corner.x) / size), 0, frames - 1);
    if (ImGui_IsItemHovered(0)) {
        ImGui_SetTooltip("Frame %d", under + 1);
    }
    for (int i = 0; i < frames; i++) {
        const ImVec2 from = {corner.x + size * (float)i, corner.y}, to = {from.x + size - gap, corner.y + height};
        const ImU32 color = i == *frame ? IM_COL32(66, 120, 200, 255) : i == shown ? IM_COL32(80, 90, 120, 255)
                                                                                 : IM_COL32(48, 48, 58, 255);
        ImDrawList_AddRectFilledEx(list, from, to, color, SDL_min(3, size / 4), 0);
        if (has_key(graph, selected, i)) {
            const ImVec2 middle = {(from.x + to.x) / 2, (from.y + to.y) / 2};
            ImDrawList_AddQuadFilled(list, (ImVec2){middle.x, middle.y - mark}, (ImVec2){middle.x + mark, middle.y},
                (ImVec2){middle.x, middle.y + mark}, (ImVec2){middle.x - mark, middle.y}, IM_COL32(255, 120, 120, 255));
        }
    }
    if (ImGui_IsItemActive() && under != *frame) {
        *frame = under;
        return true;
    }
    return false;
}
