// SPDX-License-Identifier: GPL-3.0-or-later
#include "paint.h"

#include "number.h"
#include "painting.h"

#include <SDL3/SDL.h>
#include <math.h>

// The setting of a Paint node that is the number of its painting.
#define PAINTING 1
#define MAX_BRUSH 8

typedef enum {
    TOOL_PENCIL,
    TOOL_ERASER,
    TOOL_FILL,
    TOOL_PICK,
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

// Where the last pixels of a painting were. Undo brings back an older number, so it also brings back its place.
typedef struct {
    int painting, x, y;
} End;

static End ends[64];
static int end_count;

static const End *find_end(int painting)
{
    for (int i = end_count - 1; i >= 0 && i >= end_count - (int)SDL_arraysize(ends); i--) {
        if (ends[i % SDL_arraysize(ends)].painting == painting) {
            return &ends[i % SDL_arraysize(ends)];
        }
    }
    return NULL;
}

static void keep_end(int painting, int x, int y)
{
    const bool again = end_count > 0 && ends[(end_count - 1) % SDL_arraysize(ends)].painting == painting;
    end_count += again ? 0 : 1;
    ends[(end_count - 1) % SDL_arraysize(ends)] = (End){painting, x, y};
}

static Color brush_color(void)
{
    return brush.tool == TOOL_ERASER ? (Color){0} : (Color){(Uint8)(brush.color / 65536),
        (Uint8)(brush.color / 256 % 256), (Uint8)(brush.color % 256), 255};
}

static const int first_colors[] = {0x1B1726, 0x514C66, 0x8A8799, 0xC5D5D8, 0xFBF0D0, 0xF2C078, 0xD98452, 0xA8504A,
    0x6B3A4A, 0x5C3A2E, 0x9A6A44, 0xA9BF6A, 0x5A8F58, 0x2F5D5A, 0x3F6FA0, 0x74B4C9};

static int count_colors(const Graph *graph)
{
    return graph->color_count > 0 ? graph->color_count : (int)SDL_arraysize(first_colors);
}

static int count_columns(void)
{
    return SDL_max((int)(ImGui_GetContentRegionAvail().x / (ImGui_GetFrameHeight() + 2)), 1);
}

float paint_colors_height(const Graph *graph)
{
    const int rows = (count_colors(graph) + count_columns() - 1) / count_columns();
    return (float)rows * (ImGui_GetFrameHeight() + ImGui_GetStyle()->ItemSpacing.y);
}

void paint_show_colors(const Graph *graph)
{
    const int count = count_colors(graph), columns = count_columns();
    const float size = ImGui_GetFrameHeight();
    for (int i = 0; i < count; i++) {
        const int color = graph->color_count > 0 ? graph->colors[i] : first_colors[i];
        const ImVec4 shown = {(float)(color / 65536) / 255, (float)(color / 256 % 256) / 255,
            (float)(color % 256) / 255, 1};
        ImGui_PushIDInt(i);
        if (ImGui_ColorButtonEx("##color", shown, ImGuiColorEditFlags_NoTooltip, (ImVec2){size, size})) {
            paint_take(color);
        }
        if (color == brush.color) {
            const ImVec2 from = ImGui_GetItemRectMin(), to = ImGui_GetItemRectMax();
            ImDrawList_AddRectEx(ImGui_GetWindowDrawList(), from, to, IM_COL32_WHITE, 2, 2, 0);
        }
        ImGui_PopID();
        if ((i + 1) % columns > 0 && i + 1 < count) {
            ImGui_SameLineEx(0, 2);
        }
    }
}

static void show_own_color(void)
{
    float parts[] = {(float)(brush.color / 65536) / 255, (float)(brush.color / 256 % 256) / 255,
        (float)(brush.color % 256) / 255};
    if (ImGui_ColorEdit3("Color", parts, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_DisplayHex)) {
        brush.color = (int)(SDL_lroundf(parts[0] * 255) * 65536 + SDL_lroundf(parts[1] * 255) * 256
            + SDL_lroundf(parts[2] * 255));
    }
    ImGui_SetItemTooltip("The color you paint with. Click on it for any other one");
}

// A button that stays lit while it is on.
static bool show_switch(const char *name, bool on, const char *help)
{
    ImGui_PushStyleColor(ImGuiCol_Button, on ? IM_COL32(66, 104, 170, 255) : IM_COL32(48, 48, 58, 255));
    const bool pressed = ImGui_ButtonEx(name, (ImVec2){PAINT_TOOLS_WIDTH * ImGui_GetFontSize(), 0});
    ImGui_PopStyleColor();
    ImGui_SetItemTooltip("%s", help);
    return pressed;
}

bool paint_show_tools(void)
{
    // The keys are those of Aseprite.
    static const struct {
        const char *name, *help;
        ImGuiKey key;
    } tools[] = {{"Pencil", "Drag in the picture to paint (B). Hold Shift and click for a straight line", ImGuiKey_B},
        {"Eraser", "Drag in the picture to take pixels away (E). Press E again for the pencil", ImGuiKey_E},
        {"Fill", "Click on an area to give it the color, up to where another one begins (G)", ImGuiKey_G},
        {"Pick color", "Click on a color in the picture to paint with it (I). A right click always does that",
            ImGuiKey_I}};
    const bool keys = !ImGui_GetIO()->WantTextInput && !ImGui_GetIO()->KeyCtrl
        && !ImGui_IsPopupOpen(NULL, ImGuiPopupFlags_AnyPopup);
    ImGui_BeginGroup();
    for (int i = 0; i < 4; i++) {
        if (show_switch(tools[i].name, (int)brush.tool == i, tools[i].help)) {
            brush.tool = (Tool)i;
        }
        // Without repeating, or the eraser would go on and off while its key is held.
        if (keys && ImGui_IsKeyPressedEx(tools[i].key, false)) {
            brush.tool = i == TOOL_ERASER && brush.tool == TOOL_ERASER ? TOOL_PENCIL : (Tool)i;
        }
    }
    ImGui_Spacing();
    if (show_switch("Mirror", brush.mirror, "Paints the other side too, for faces and everything else that is the "
                                            "same on both sides")) {
        brush.mirror = !brush.mirror;
    }
    ImGui_Spacing();
    show_own_color();
    ImGui_SetNextItemWidth(PAINT_TOOLS_WIDTH * ImGui_GetFontSize());
    double size = brush.size;
    show_number("##size", &(NumberInfo){1, MAX_BRUSH, MAX_BRUSH, "Size %.0f", NULL, false}, &size);
    ImGui_SetItemTooltip("How many pixels wide the brush is (Ctrl and the wheel)");
    brush.size = (int)size;
    ImGui_Spacing();
    const bool opens = show_switch("Open PNG...", false, "Makes a painting of a picture that you have already. "
                                                         "It replaces this one");
    ImGui_EndGroup();
    return opens;
}

void paint_resize(int step)
{
    brush.size = SDL_clamp(brush.size + step, 1, MAX_BRUSH);
}

bool paint_picks(void)
{
    return brush.tool == TOOL_PICK;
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
    const double shift = brush.tool < TOOL_FILL && brush.size % 2 == 0 ? 0.5 : 0;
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

// Goes from one place to another in single pixels. Returns false after the last one.
static bool step_along(int from_x, int from_y, int step, int *x, int *y)
{
    const int steps = SDL_max(SDL_max(SDL_abs(*x - from_x), SDL_abs(*y - from_y)), 1);
    *x = (int)lround(from_x + (*x - from_x) * (double)step / steps);
    *y = (int)lround(from_y + (*y - from_y) * (double)step / steps);
    return step <= steps;
}

// Everything between the last place and this one, because a fast mouse skips many pixels.
static bool draw_line_to(int painting, int x, int y)
{
    bool changed = false;
    for (int i = 1, next_x = x, next_y = y; step_along(brush.x, brush.y, i, &next_x, &next_y); i++) {
        changed = dab(painting, next_x, next_y) || changed;
        next_x = x;
        next_y = y;
    }
    brush.x = x;
    brush.y = y;
    keep_end(painting, x, y);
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
    const End *end = find_end((int)node->settings[PAINTING]);
    if (changed && end != NULL) {
        keep_end(filled, end->x, end->y);
    }
    node->settings[PAINTING] = changed ? filled : node->settings[PAINTING];
    return changed;
}

// Finds the corners of what the brush covers.
static void find_corners(Line frame, Screen screen, int x, int y, bool mirrored, ImVec2 corners[4])
{
    const int size = brush.tool >= TOOL_FILL ? 1 : brush.size, start = x - size / 2;
    const int left = mirrored ? -start - size : start, top = y - size / 2;
    for (int i = 0; i < 4; i++) {
        const Point place = {left + (i == 1 || i == 2 ? size : 0), top + (i >= 2 ? size : 0)};
        corners[i] = points_show_at(frame, screen, place);
    }
}

// Shows the straight line that a click would paint. The eraser has the gray of an empty picture.
static void show_line(Line frame, Screen screen, const End *from, int x, int y)
{
    const Color color = brush_color();
    const ImU32 shown = color.a > 0 ? IM_COL32(color.r, color.g, color.b, 255) : IM_COL32(100, 100, 100, 255);
    for (int i = 0, next_x = x, next_y = y; step_along(from->x, from->y, i, &next_x, &next_y); i++) {
        for (int side = 0; side < (brush.mirror ? 2 : 1); side++) {
            ImVec2 corners[4];
            find_corners(frame, screen, next_x, next_y, side == 1, corners);
            ImDrawList_AddQuadFilled(ImGui_GetWindowDrawList(), corners[0], corners[1], corners[2], corners[3], shown);
        }
        next_x = x;
        next_y = y;
    }
}

// Shows which pixels a click would change.
static void show_brush(Line frame, Screen screen, int x, int y)
{
    for (int side = 0; side < (brush.mirror ? 2 : 1); side++) {
        ImVec2 corners[4];
        find_corners(frame, screen, x, y, side == 1, corners);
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
    const End *end = brush.tool < TOOL_FILL && ImGui_GetIO()->KeyShift ? find_end((int)node->settings[PAINTING]) : NULL;
    if (found && inside && (ImGui_IsItemHovered(0) || held)) {
        if (end != NULL && !brush.busy) {
            show_line(used, screen, end, x, y);
        }
        show_brush(used, screen, x, y);
    }
    // A stroke can leave the picture, but it can't start outside.
    if (paint_picks() || !held || !found || (!inside && !brush.busy)) {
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
        brush.x = end != NULL ? end->x : x;
        brush.y = end != NULL ? end->y : y;
        return draw_line_to(copy, x, y);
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
    brush.tool = brush.tool == TOOL_ERASER || brush.tool == TOOL_PICK ? TOOL_PENCIL : brush.tool;
}
