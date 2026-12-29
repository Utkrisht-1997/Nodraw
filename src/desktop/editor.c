// SPDX-License-Identifier: GPL-3.0-or-later
#include "editor.h"

#include "layout.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

#define RGB(red, green, blue) (0xFF000000u | (ImU32)(blue) << 16 | (ImU32)(green) << 8 | (ImU32)(red))

// Only dots of the same colour can be connected.
static const ImU32 type_colors[] = {
    [VALUE_PART] = RGB(230, 180, 80),
    [VALUE_OBJECT] = RGB(110, 190, 120),
    [VALUE_SHADED] = RGB(170, 170, 180),
    [VALUE_PALETTE] = RGB(210, 120, 200),
    [VALUE_IMAGE] = RGB(90, 170, 240),
};

static const char *const input_names[NODE_KIND_COUNT][NODE_MAX_INPUTS] = {
    [NODE_ASSEMBLE] = {"Blade", "Guard", "Handle", "Pommel"},
    [NODE_ROTATE] = {"Object"},
    [NODE_SHADE] = {"Object"},
    [NODE_COLOR] = {"Shaded", "Palette"},
    [NODE_OUTLINE] = {"Image"},
};

// All sizes are for a text size of 16 and grow with it.
static float unit(void)
{
    return ImGui_GetFontSize() / 16;
}

static void show_dot(ImDrawList *list, float x, float y, ValueType type)
{
    ImDrawList_AddCircleFilled(list, (ImVec2){x, y}, 5 * unit(), type_colors[type], 0);
}

static void show_box(ImDrawList *list, NodeKind kind, float x, float y)
{
    const NodeInfo *info = node_info(kind);
    const float u = unit(), round = 6 * u, text_top = 6 * u;
    const float right = x + BOX_WIDTH * u, title_bottom = y + TITLE_HEIGHT * u;
    const float bottom = y + (float)box_height(kind) * u;

    const ImVec2 corner = {x, y};
    ImDrawList_AddRectFilledEx(list, corner, (ImVec2){right, bottom}, RGB(41, 41, 51), round, 0);
    ImDrawList_AddRectFilledEx(list, corner, (ImVec2){right, title_bottom}, RGB(58, 74, 110), round,
        ImDrawFlags_RoundCornersTop);
    ImDrawList_AddRectEx(list, corner, (ImVec2){right, bottom}, RGB(72, 72, 86), round, 1, 0);
    ImDrawList_AddText(list, (ImVec2){x + 10 * u, y + text_top}, RGB(240, 240, 245), info->name);
    show_dot(list, right, y + TITLE_HEIGHT * u / 2, info->output);

    for (int i = 0; i < info->input_count; i++) {
        const float top = title_bottom + (i * ROW_HEIGHT + 5) * u;
        ImDrawList_AddText(list, (ImVec2){x + 12 * u, top + 4 * u}, RGB(200, 200, 210), input_names[kind][i]);
        show_dot(list, x, top + ROW_HEIGHT * u / 2, info->inputs[i]);
    }
}

void show_nodes(const Graph *graph, float width)
{
    ImGui_SetNextWindowPos((ImVec2){0, 0}, ImGuiCond_Always);
    ImGui_SetNextWindowSize((ImVec2){width, ImGui_GetIO()->DisplaySize.y}, ImGuiCond_Always);
    ImGui_Begin("Nodes", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground);
    Point places[GRAPH_MAX_NODES];
    const Point size = layout_nodes(graph, places);
    // Smaller text makes everything smaller, until all nodes fit.
    const float normal = unit();
    const float across = width / ((float)size.x * normal);
    const float down = ImGui_GetIO()->DisplaySize.y / ((float)size.y * normal);
    const float fit = SDL_min(SDL_min(across, down), 1);
    // Text sizes are rounded to whole pixels. Up would be too large.
    ImGui_PushFontFloat(NULL, SDL_floorf(16 * normal * fit) / normal);
    const float top = (ImGui_GetIO()->DisplaySize.y - (float)size.y * unit()) / 2;
    for (int i = 0; i < graph->count; i++) {
        show_box(ImGui_GetWindowDrawList(), graph->nodes[i].kind, (float)places[i].x * unit(),
            top + (float)places[i].y * unit());
    }
    ImGui_PopFont();
    ImGui_End();
}
