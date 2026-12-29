// SPDX-License-Identifier: GPL-3.0-or-later
#include "editor.h"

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

static void show_box(ImDrawList *list, NodeKind kind, float x, float y, bool highlighted)
{
    const NodeInfo *info = node_info(kind);
    const float u = unit(), round = 6 * u, text_top = 6 * u;
    const float right = x + BOX_WIDTH * u, title_bottom = y + TITLE_HEIGHT * u;
    const float bottom = y + (float)box_height(kind) * u;

    const ImVec2 corner = {x, y};
    ImDrawList_AddRectFilledEx(list, corner, (ImVec2){right, bottom}, RGB(41, 41, 51), round, 0);
    ImDrawList_AddRectFilledEx(list, corner, (ImVec2){right, title_bottom}, RGB(58, 74, 110), round,
        ImDrawFlags_RoundCornersTop);
    ImDrawList_AddRectEx(list, corner, (ImVec2){right, bottom}, highlighted ? RGB(150, 170, 220) : RGB(72, 72, 86),
        round, 1, 0);
    ImDrawList_AddText(list, (ImVec2){x + 10 * u, y + text_top}, RGB(240, 240, 245), info->name);
    show_dot(list, right, y + TITLE_HEIGHT * u / 2, info->output);

    for (int i = 0; i < info->input_count; i++) {
        const float top = title_bottom + (i * ROW_HEIGHT + 5) * u;
        ImDrawList_AddText(list, (ImVec2){x + 12 * u, top + 4 * u}, RGB(200, 200, 210), input_names[kind][i]);
        show_dot(list, x, top + ROW_HEIGHT * u / 2, info->inputs[i]);
    }
}

static bool is_inside(const Editor *editor, const Graph *graph, int index, Point mouse)
{
    const Point corner = editor->places[index];
    return mouse.x >= corner.x && mouse.x < corner.x + BOX_WIDTH && mouse.y >= corner.y
        && mouse.y < corner.y + box_height(graph->nodes[index].kind);
}

// Where boxes overlap, this finds the one that is drawn on top.
static int find_node(const Editor *editor, const Graph *graph, Point mouse)
{
    if (editor->front != NO_NODE && is_inside(editor, graph, editor->front, mouse)) {
        return editor->front;
    }
    for (int i = graph->count - 1; i >= 0; i--) {
        if (is_inside(editor, graph, i, mouse)) {
            return i;
        }
    }
    return NO_NODE;
}

// Returns the node to highlight, or NO_NODE.
static int drag_nodes(Editor *editor, const Graph *graph, Point mouse)
{
    if (!ImGui_IsMouseDown(ImGuiMouseButton_Left)) {
        editor->dragged = NO_NODE;
    }
    if (editor->dragged != NO_NODE) {
        editor->places[editor->dragged] = (Point){mouse.x - editor->grip.x, mouse.y - editor->grip.y};
        return editor->dragged;
    }
    const int node = ImGui_IsWindowHovered(0) ? find_node(editor, graph, mouse) : NO_NODE;
    if (node != NO_NODE && ImGui_IsMouseClicked(ImGuiMouseButton_Left)) {
        editor->dragged = editor->front = node;
        editor->grip = (Point){mouse.x - editor->places[node].x, mouse.y - editor->places[node].y};
    }
    return node;
}

void editor_arrange(Editor *editor, const Graph *graph)
{
    editor->size = layout_nodes(graph, editor->places);
    editor->dragged = NO_NODE;
    editor->front = NO_NODE;
}

void show_nodes(Editor *editor, const Graph *graph, float width)
{
    const float height = ImGui_GetIO()->DisplaySize.y;
    ImGui_SetNextWindowPos((ImVec2){0, 0}, ImGuiCond_Always);
    ImGui_SetNextWindowSize((ImVec2){width, height}, ImGuiCond_Always);
    ImGui_Begin("Nodes", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground);
    // Smaller text makes everything smaller, until all nodes fit.
    const float normal = unit();
    const float across = width / ((float)editor->size.x * normal);
    const float down = height / ((float)editor->size.y * normal);
    const float fit = SDL_min(SDL_min(across, down), 1);
    // Text sizes are rounded to whole pixels. Up would be too large.
    ImGui_PushFontFloat(NULL, SDL_floorf(16 * normal * fit) / normal);

    const float u = unit();
    const float top = (height - (float)editor->size.y * u) / 2;
    // Keeping the mouse inside means that no box can get lost outside.
    const ImVec2 mouse = ImGui_GetIO()->MousePos;
    const Point inside = {SDL_clamp(mouse.x, 0, width) / u, (SDL_clamp(mouse.y, 0, height) - top) / u};
    const int highlighted = drag_nodes(editor, graph, inside);
    for (int i = 0; i <= graph->count; i++) {
        // The one in front comes last instead of in its normal place.
        const int index = i < graph->count ? i : editor->front;
        if (index != NO_NODE && (i == graph->count || i != editor->front)) {
            const Point place = editor->places[index];
            show_box(ImGui_GetWindowDrawList(), graph->nodes[index].kind, (float)place.x * u, top + (float)place.y * u,
                index == highlighted);
        }
    }
    ImGui_PopFont();
    ImGui_End();
}
