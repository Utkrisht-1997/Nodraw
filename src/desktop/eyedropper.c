// SPDX-License-Identifier: GPL-3.0-or-later
#include "eyedropper.h"

#include <dcimgui.h>

typedef enum {
    IDLE,
    STARTED, // The window that catches the click is not open yet.
    LOOKING,
    CLICKED, // The color is read when this frame is drawn.
    DONE,
} State;

// There is only one mouse, so there is only one eyedropper.
static struct {
    State state;
    unsigned int target;
    Uint8 r, g, b;
} dropper;

void eyedropper_start(unsigned int target)
{
    dropper.state = STARTED;
    dropper.target = target;
}

bool eyedropper_take(unsigned int target, double *value)
{
    if (dropper.state != DONE || dropper.target != target) {
        return false;
    }
    dropper.state = IDLE;
    *value = dropper.r * 65536 + dropper.g * 256 + dropper.b;
    return true;
}

static void show_sample(void)
{
    const ImVec2 mouse = ImGui_GetMousePos(), window = ImGui_GetIO()->DisplaySize;
    const float size = ImGui_GetFontSize() * 2.5f, gap = ImGui_GetFontSize();
    // On the other side near an edge. It must never cover the pixel below the mouse.
    const float x = mouse.x + gap + size < window.x ? mouse.x + gap : mouse.x - gap - size;
    const float y = mouse.y + gap + size < window.y ? mouse.y + gap : mouse.y - gap - size;
    const ImVec2 from = {x, y}, to = {x + size, y + size};
    ImDrawList *list = ImGui_GetWindowDrawList();
    ImDrawList_AddRectFilled(list, from, to, IM_COL32(dropper.r, dropper.g, dropper.b, 255));
    // Black and white, so that it stands out on every background.
    ImDrawList_AddRectEx(list, from, to, IM_COL32(0, 0, 0, 255), 0, 4, 0);
    ImDrawList_AddRectEx(list, from, to, IM_COL32(255, 255, 255, 255), 0, 2, 0);
}

void eyedropper_show(void)
{
    if (dropper.state == STARTED) {
        ImGui_OpenPopup("Eyedropper", 0);
        dropper.state = LOOKING;
    }
    if (dropper.state != LOOKING) {
        return;
    }
    // Covers everything without being visible, so that the click reaches nothing else.
    ImGui_SetNextWindowPos((ImVec2){0, 0}, ImGuiCond_Always);
    ImGui_SetNextWindowSize(ImGui_GetIO()->DisplaySize, ImGuiCond_Always);
    ImGui_SetNextWindowBgAlpha(0);
    ImGui_PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0);
    const bool open = ImGui_BeginPopup("Eyedropper", ImGuiWindowFlags_NoMove);
    ImGui_PopStyleVar();
    if (!open) {
        dropper.state = IDLE;
        return;
    }
    show_sample();
    if (ImGui_IsMouseClicked(ImGuiMouseButton_Left)) {
        dropper.state = CLICKED;
        ImGui_CloseCurrentPopup();
    } else if (ImGui_IsKeyPressed(ImGuiKey_Escape) || ImGui_IsMouseClicked(ImGuiMouseButton_Right)) {
        dropper.state = IDLE;
        ImGui_CloseCurrentPopup();
    }
    ImGui_EndPopup();
}

void eyedropper_read(SDL_Renderer *renderer)
{
    if (dropper.state != LOOKING && dropper.state != CLICKED) {
        return;
    }
    // The mouse counts in units of the window, which can be larger than pixels.
    const ImVec2 mouse = ImGui_GetMousePos(), scale = ImGui_GetIO()->DisplayFramebufferScale;
    const SDL_Rect pixel = {(int)(mouse.x * scale.x), (int)(mouse.y * scale.y), 1, 1};
    SDL_Surface *surface = SDL_RenderReadPixels(renderer, &pixel);
    const bool read = surface != NULL
        && SDL_ReadSurfacePixel(surface, 0, 0, &dropper.r, &dropper.g, &dropper.b, NULL);
    SDL_DestroySurface(surface);
    if (dropper.state == CLICKED) {
        dropper.state = read ? DONE : IDLE;
    }
}
