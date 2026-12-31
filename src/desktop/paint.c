// SPDX-License-Identifier: GPL-3.0-or-later
#include "paint.h"

#include "painting.h"

#include <SDL3/SDL.h>
#include <math.h>

// The setting of a Paint node that is the number of its painting.
#define PAINTING 1

typedef enum {
    TOOL_PENCIL,
    TOOL_ERASER,
    TOOL_FILL,
} Tool;

// What the user has chosen stays for the next node.
static struct {
    Tool tool;
    int size, color;
    bool mirror;
    // While the mouse paints: the last pixel, and the frame at the start. If the painting is centered, it moves while
    // it grows, so a newer frame would run away from the mouse.
    bool busy;
    int x, y;
    Line frame;
} brush = {.size = 1, .color = 0x2A2440};

static Color brush_color(void)
{
    return brush.tool == TOOL_ERASER ? (Color){0} : (Color){(Uint8)(brush.color / 65536),
        (Uint8)(brush.color / 256 % 256), (Uint8)(brush.color % 256), 255};
}

static void show_swatches(const Graph *graph)
{
    static const int first[] = {0x1B1726, 0x514C66, 0x8A8799, 0xC5D5D8, 0xFBF0D0, 0xF2C078, 0xD98452, 0xA8504A,
        0x6B3A4A, 0x5C3A2E, 0x9A6A44, 0xA9BF6A, 0x5A8F58, 0x2F5D5A, 0x3F6FA0, 0x74B4C9};
    const bool own = graph->color_count > 0;
    const int count = own ? graph->color_count : (int)SDL_arraysize(first), columns = 8;
    const float size = ImGui_GetFrameHeight();
    for (int i = 0; i < count; i++) {
        const int color = own ? graph->colors[i] : first[i];
        const ImVec4 shown = {(float)(color / 65536) / 255, (float)(color / 256 % 256) / 255,
            (float)(color % 256) / 255, 1};
        ImGui_PushIDInt(i);
        if (i % columns > 0) {
            ImGui_SameLineEx(0, 2);
        }
        if (ImGui_ColorButtonEx("##color", shown, ImGuiColorEditFlags_NoTooltip, (ImVec2){size, size})) {
            brush.color = color;
            brush.tool = brush.tool == TOOL_ERASER ? TOOL_PENCIL : brush.tool;
        }
        if (color == brush.color) {
            const ImVec2 from = ImGui_GetItemRectMin(), to = ImGui_GetItemRectMax();
            ImDrawList_AddRectEx(ImGui_GetWindowDrawList(), from, to, IM_COL32_WHITE, 2, 2, 0);
        }
        ImGui_PopID();
    }
}

bool paint_show_tools(const Graph *graph, bool *large)
{
    static const char *const names[] = {"Pencil", "Eraser", "Fill"};
    static const char *const help[] = {"Drag in the picture to paint", "Drag in the picture to take pixels away",
        "Click on an area to give it the color, up to where another one begins"};
    ImGui_SeparatorText("Paint");
    for (int i = 0; i < 3; i++) {
        if (i > 0) {
            ImGui_SameLine();
        }
        if (ImGui_RadioButton(names[i], (int)brush.tool == i)) {
            brush.tool = (Tool)i;
        }
        ImGui_SetItemTooltip("%s", help[i]);
    }
    show_swatches(graph);
    float parts[] = {(float)(brush.color / 65536) / 255, (float)(brush.color / 256 % 256) / 255,
        (float)(brush.color % 256) / 255};
    if (ImGui_ColorEdit3("##own", parts, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_DisplayHex)) {
        brush.color = (int)(SDL_lroundf(parts[0] * 255) * 65536 + SDL_lroundf(parts[1] * 255) * 256
            + SDL_lroundf(parts[2] * 255));
    }
    ImGui_SetItemTooltip("Any other color. Or right-click in the picture, to take the color that is there");
    ImGui_SameLine();
    ImGui_SetNextItemWidth(ImGui_GetFontSize() * 5);
    ImGui_SliderIntEx("##size", &brush.size, 1, 8, "Size %d", ImGuiSliderFlags_AlwaysClamp);
    ImGui_SameLine();
    ImGui_Checkbox("Mirror", &brush.mirror);
    ImGui_SetItemTooltip("Paints the other side too, for faces and everything else that is the same on both sides");
    if (ImGui_Button(*large ? "Back to the nodes" : "Large view")) {
        *large = !*large;
    }
    ImGui_SameLine();
    const bool opens = ImGui_Button("Open PNG...");
    ImGui_SetItemTooltip("Makes a painting of a picture that you have already. It replaces this one");
    return opens;
}

// The pixel below the mouse, seen from the middle of the painting. Returns false if there is none.
static bool find_pixel(Line frame, Screen screen, ImVec2 mouse, int *x, int *y)
{
    Point place;
    if (!points_find(frame, screen, mouse, &place) || fabs(place.x) > PAINTING_MAX_SIZE
        || fabs(place.y) > PAINTING_MAX_SIZE) {
        return false;
    }
    // A brush with an even size has its middle between two pixels.
    const double shift = brush.tool != TOOL_FILL && brush.size % 2 == 0 ? 0.5 : 0;
    *x = (int)floor(place.x + shift);
    *y = (int)floor(place.y + shift);
    return true;
}

// The left end of what the brush covers. On the other side, it is the same but mirrored.
static int brush_start(int middle, bool mirrored)
{
    const int start = middle - brush.size / 2;
    return mirrored ? -start - brush.size : start;
}

static bool dab(int painting, int x, int y)
{
    bool changed = false;
    for (int side = 0; side < (brush.mirror ? 2 : 1); side++) {
        const int left = brush_start(x, side == 1), top = brush_start(y, false);
        for (int i = 0; i < brush.size * brush.size; i++) {
            const bool drawn = painting_draw(painting, left + i % brush.size, top + i / brush.size, brush_color());
            changed = drawn || changed;
        }
    }
    return changed;
}

// Everything between the last place and this one, because a fast mouse skips many pixels.
static bool draw_line_to(int painting, int x, int y)
{
    const int steps = SDL_max(SDL_max(SDL_abs(x - brush.x), SDL_abs(y - brush.y)), 1);
    bool changed = false;
    for (int i = 1; i <= steps; i++) {
        const double along = (double)i / steps;
        const int next_x = (int)lround(brush.x + (x - brush.x) * along);
        const int next_y = (int)lround(brush.y + (y - brush.y) * along);
        changed = dab(painting, next_x, next_y) || changed;
    }
    brush.x = x;
    brush.y = y;
    return changed;
}

// Fills up to the edges of the picture. Turned, it needs a larger area to cover all of it.
static bool fill(Node *node, Line frame, Screen screen, int width, int height, int x, int y)
{
    int left = x, top = y, right = x, bottom = y;
    for (int i = 0; i < 4; i++) {
        const ImVec2 corner = {screen.corner.x + (float)(i % 2 * width) * screen.zoom,
            screen.corner.y + (float)(i / 2 * height) * screen.zoom};
        Point place;
        if (points_find(frame, screen, corner, &place)) {
            left = SDL_min(left, (int)floor(place.x + 0.001));
            top = SDL_min(top, (int)floor(place.y + 0.001));
            right = SDL_max(right, (int)ceil(place.x - 0.001));
            bottom = SDL_max(bottom, (int)ceil(place.y - 0.001));
        }
    }
    int filled = (int)node->settings[PAINTING];
    for (int side = 0; side < (brush.mirror ? 2 : 1) && filled >= 0; side++) {
        filled = painting_fill(filled, side == 0 ? x : -x - 1, y, brush_color(), left, top, right, bottom);
    }
    const bool changed = filled >= 0 && filled != (int)node->settings[PAINTING];
    node->settings[PAINTING] = changed ? filled : node->settings[PAINTING];
    return changed;
}

// Shows which pixels a click would change.
static void show_brush(Line frame, Screen screen, int x, int y)
{
    const int size = brush.tool == TOOL_FILL ? 1 : brush.size;
    for (int side = 0; side < (brush.mirror ? 2 : 1); side++) {
        const int start = x - size / 2;
        const int left = side == 0 ? start : -start - size, top = y - size / 2;
        ImVec2 corners[4];
        for (int i = 0; i < 4; i++) {
            const Point place = {left + (i == 1 || i == 2 ? size : 0), top + (i >= 2 ? size : 0)};
            corners[i] = points_show_at(frame, screen, place);
        }
        ImDrawList *list = ImGui_GetWindowDrawList();
        ImDrawList_AddQuadEx(list, corners[0], corners[1], corners[2], corners[3], IM_COL32_BLACK, 3, 0);
        ImDrawList_AddQuadEx(list, corners[0], corners[1], corners[2], corners[3], IM_COL32_WHITE, 1, 0);
    }
}

bool paint_show(Node *node, Line frame, Screen screen, int width, int height)
{
    const ImVec2 mouse = ImGui_GetIO()->MousePos;
    const Line used = brush.busy ? brush.frame : frame;
    int x = 0, y = 0;
    const bool found = find_pixel(used, screen, mouse, &x, &y);
    const float right = (mouse.x - screen.corner.x) / screen.zoom, down = (mouse.y - screen.corner.y) / screen.zoom;
    const bool inside = right >= 0 && down >= 0 && right < (float)width && down < (float)height;
    // There can be a second view of the picture, so not being held here doesn't mean that the stroke is over.
    brush.busy = brush.busy && ImGui_IsMouseDown(ImGuiMouseButton_Left);
    const bool held = ImGui_IsItemActive();
    if (found && inside && (ImGui_IsItemHovered(0) || held)) {
        show_brush(used, screen, x, y);
    }
    // A stroke can leave the picture, but it can't start outside.
    if (!held || !found || (!inside && !brush.busy)) {
        return false;
    }
    if (ImGui_IsItemActivated() && brush.tool == TOOL_FILL) {
        return fill(node, frame, screen, width, height, x, y);
    }
    if (ImGui_IsItemActivated()) {
        // From now on, only this node has the number. So the pixels can change without a new one each time.
        const int copy = painting_copy((int)node->settings[PAINTING]);
        if (copy < 0) {
            return false;
        }
        node->settings[PAINTING] = copy;
        brush.busy = true;
        brush.frame = frame;
        brush.x = x;
        brush.y = y;
        return dab(copy, x, y);
    }
    return brush.busy && (x != brush.x || y != brush.y) && draw_line_to((int)node->settings[PAINTING], x, y);
}

void paint_set(Node *node, int painting)
{
    node->settings[PAINTING] = painting;
}

void paint_take(int color)
{
    brush.color = color;
    brush.tool = brush.tool == TOOL_ERASER ? TOOL_PENCIL : brush.tool;
}
