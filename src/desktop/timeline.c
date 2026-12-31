// SPDX-License-Identifier: GPL-3.0-or-later
#include "timeline.h"

#include "picture.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

// The frame that the open menu is about, and the last one that was copied, or -1.
static int chosen, copied = -1;

// Returns true if something has changed. Reason says if that wasn't possible for all of it.
static bool show_menu(Graph *graph, int selected, Timing timing, const char **reason)
{
    if (!ImGui_BeginPopup("Frame", 0)) {
        return false;
    }
    static const char *const ways[] = {"Smooth", "Even speed", "Jump"};
    const bool keys = animation_has_keys(graph, selected, chosen);
    const int way = animation_get_way(graph, selected, chosen);
    bool changed = false;
    ImGui_TextDisabled("%s, frame %d", selected == NO_NODE ? "All nodes" : graph->nodes[selected].name, chosen + 1);
    for (int i = 0; i < 3; i++) {
        if (ImGui_MenuItemEx(ways[i], NULL, way == i, keys)) {
            animation_set_way(graph, selected, chosen, (KeyWay)i);
            changed = true;
        }
    }
    ImGui_Separator();
    if (ImGui_MenuItem("Copy this frame")) {
        copied = chosen;
    }
    if (ImGui_MenuItemEx("Paste here", NULL, false, copied >= 0 && copied < timing.frames && copied != chosen)) {
        const bool room = animation_copy(graph, selected, timing, copied, chosen);
        *reason = room ? "" : "Some nodes have no room for more keys.";
        changed = true;
    }
    ImGui_Separator();
    if (ImGui_MenuItemEx("Remove keys here", NULL, false, keys)) {
        animation_remove(graph, selected, chosen);
        changed = true;
    }
    if (ImGui_MenuItem("Remove all keys")) {
        animation_remove(graph, selected, -1);
        changed = true;
    }
    ImGui_EndPopup();
    return changed;
}

bool timeline_show(Graph *graph, int selected, Timing timing, SDL_Texture *const *pictures, int shown, int *frame,
    const char **reason)
{
    const int frames = timing.frames;
    const ImVec2 corner = ImGui_GetCursorScreenPos(), room = ImGui_GetContentRegionAvail();
    // The line below the picture has the number and the mark.
    const float line = ImGui_GetFontSize() * 1.2f, height = SDL_max(room.y, line);
    const float size = SDL_min(room.x / (float)frames, SDL_max(1.2f * height, 4 * line));
    const float gap = SDL_min(4, size / 6), mark = SDL_min(size, line) * 0.25f;
    ImDrawList *list = ImGui_GetWindowDrawList();
    ImGui_InvisibleButton("frames", (ImVec2){size * (float)frames, height}, 0);
    const int under = SDL_clamp((int)((ImGui_GetIO()->MousePos.x - corner.x) / size), 0, frames - 1);
    ImGui_SetItemTooltip("Frame %d. Right-click for more", under + 1);
    for (int i = 0; i < frames; i++) {
        const ImVec2 from = {corner.x + size * (float)i, corner.y}, to = {from.x + size - gap, corner.y + height};
        const ImU32 color = i == *frame ? IM_COL32(48, 88, 150, 255) : i == shown ? IM_COL32(80, 90, 120, 255)
                                                                                 : IM_COL32(48, 48, 58, 255);
        ImDrawList_AddRectFilledEx(list, from, to, color, SDL_min(3, size / 4), 0);
        if (pictures[i] != NULL && height > 2 * line) {
            draw_small_picture(pictures[i], from.x, from.y + gap, size - gap, height - line - gap);
        }
        char number[8];
        SDL_snprintf(number, sizeof(number), "%d", i + 1);
        const float middle = (from.x + to.x) / 2, below = to.y - line / 2, width = ImGui_CalcTextSize(number).x;
        const bool fits = width + 4 * mark < size - gap;
        if (fits) {
            ImDrawList_AddText(list, (ImVec2){middle - width / 2 - mark, below - ImGui_GetFontSize() / 2},
                IM_COL32(190, 195, 210, 255), number);
        }
        if (animation_has_keys(graph, selected, i)) {
            const float x = fits ? middle + width / 2 + mark : middle;
            ImDrawList_AddQuadFilled(list, (ImVec2){x, below - mark}, (ImVec2){x + mark, below},
                (ImVec2){x, below + mark}, (ImVec2){x - mark, below}, IM_COL32(255, 120, 120, 255));
        }
    }
    if (ImGui_IsItemHovered(0) && ImGui_IsMouseClicked(ImGuiMouseButton_Right)) {
        chosen = under;
        ImGui_OpenPopup("Frame", 0);
    }
    if (show_menu(graph, selected, timing, reason)) {
        return true;
    }
    if (ImGui_IsItemActive() && under != *frame) {
        *frame = under;
        return true;
    }
    return false;
}
