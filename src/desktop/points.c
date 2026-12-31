// SPDX-License-Identifier: GPL-3.0-or-later
#include "points.h"

#include <SDL3/SDL.h>
#include <math.h>

// While a point is dragged: which one, how far from its middle, and the frame at the start. If the object is centered,
// moving a point moves everything, so a newer frame would run away from the mouse.
static struct {
    int point;
    ImVec2 grip;
    Line frame;
} held = {.point = -1};

static ImVec2 to_screen(Line frame, Screen screen, Point place)
{
    const double right = frame.from.x + place.x * (frame.to.x - frame.from.x) + place.y * (frame.down.x - frame.from.x);
    const double down = frame.from.y + place.x * (frame.to.y - frame.from.y) + place.y * (frame.down.y - frame.from.y);
    return (ImVec2){screen.corner.x + (float)right * screen.zoom, screen.corner.y + (float)down * screen.zoom};
}

// Returns false if the object is so narrow that every place in it is on one line.
static bool from_screen(Line frame, Screen screen, ImVec2 mouse, Point *place)
{
    const double x = (mouse.x - screen.corner.x) / screen.zoom - frame.from.x;
    const double y = (mouse.y - screen.corner.y) / screen.zoom - frame.from.y;
    const Point a = {frame.to.x - frame.from.x, frame.to.y - frame.from.y};
    const Point b = {frame.down.x - frame.from.x, frame.down.y - frame.from.y};
    const double area = a.x * b.y - a.y * b.x;
    if (fabs(area) < 0.001) {
        return false;
    }
    // Half pixels, so that a line can have its middle on a pixel or between two.
    place->x = SDL_clamp(round((x * b.y - y * b.x) / area * 2) / 2, -1024, 1024);
    place->y = SDL_clamp(round((a.x * y - a.y * x) / area * 2) / 2, -1024, 1024);
    return true;
}

static int find_point(const Node *node, Line frame, Screen screen, ImVec2 mouse)
{
    float nearest = ImGui_GetFontSize() * 0.6f;
    int found = -1;
    for (int i = 0; i < node->point_count; i++) {
        const ImVec2 place = to_screen(frame, screen, node->points[i].place);
        const float distance = hypotf(place.x - mouse.x, place.y - mouse.y);
        if (distance < nearest) {
            nearest = distance;
            found = i;
        }
    }
    return found;
}

static void draw_points(const Node *node, Line frame, Screen screen, int marked)
{
    ImDrawList *list = ImGui_GetWindowDrawList();
    const float size = ImGui_GetFontSize() * 0.28f;
    for (int i = 0; i < node->point_count; i++) {
        const ImVec2 place = to_screen(frame, screen, node->points[i].place);
        const ImU32 color = i == marked ? IM_COL32(255, 210, 80, 255) : IM_COL32(255, 255, 255, 255);
        // A corner is a square.
        for (int j = 0; j < 2; j++) {
            const float half = j == 0 ? size + 1.5f : size;
            const ImU32 fill = j == 0 ? IM_COL32(0, 0, 0, 255) : color;
            if (node->points[i].corner) {
                ImDrawList_AddRectFilled(list, (ImVec2){place.x - half, place.y - half},
                    (ImVec2){place.x + half, place.y + half}, fill);
            } else {
                ImDrawList_AddCircleFilled(list, place, half, fill, 0);
            }
        }
    }
}

bool points_show(Node *node, Line frame, Screen screen, bool *clicked)
{
    const ImVec2 mouse = ImGui_GetIO()->MousePos;
    const int under = ImGui_IsItemHovered(0) ? find_point(node, frame, screen, mouse) : -1;
    if (ImGui_IsItemActivated()) {
        held.point = under;
        if (under >= 0) {
            const ImVec2 place = to_screen(frame, screen, node->points[under].place);
            held.grip = (ImVec2){place.x - mouse.x, place.y - mouse.y};
            held.frame = frame;
        }
    }
    bool moved = false;
    if (ImGui_IsItemActive() && held.point >= 0 && held.point < node->point_count) {
        Point *place = &node->points[held.point].place, next;
        const ImVec2 to = {mouse.x + held.grip.x, mouse.y + held.grip.y};
        if (ImGui_IsMouseDragging(ImGuiMouseButton_Left, 2) && from_screen(held.frame, screen, to, &next)) {
            moved = next.x != place->x || next.y != place->y;
            *place = next;
        }
    }
    *clicked = *clicked && held.point < 0;
    draw_points(node, frame, screen, ImGui_IsItemActive() ? held.point : under);
    return moved;
}
