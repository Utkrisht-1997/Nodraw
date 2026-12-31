// SPDX-License-Identifier: GPL-3.0-or-later
#include "number.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

// The number that is dragged, whose window hides the mouse. And the number that is typed. 0 if there is none.
static ImGuiID dragged, typed;
static SDL_Window *hides;

void number_let_go(void)
{
    if (dragged != 0 && !ImGui_IsMouseDown(ImGuiMouseButton_Left)) {
        SDL_SetWindowRelativeMouseMode(hides, false);
        dragged = 0;
    }
}

bool show_number(const char *id, const NumberInfo *info, double *value)
{
    const ImGuiID own = ImGui_GetID(id);
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    const float width = ImGui_CalcItemWidth();
    ImGuiIO *io = ImGui_GetIO();
    if (dragged == own) {
        // The hidden mouse would stop at the edge of the screen, so only its movement counts.
        SDL_GetRelativeMouseState(&io->MouseDelta.x, NULL);
    }
    const char *zero = *value == 0 && typed != own ? info->zero : NULL;
    const float speed = SDL_clamp((float)info->usual / 200, 0.003f, 1);
    float number = (float)*value;
    ImGui_PushStyleColor(ImGuiCol_Text, zero != NULL ? 0 : ImGui_GetColorU32(ImGuiCol_Text));
    bool changed = ImGui_DragFloatEx(id, &number, speed, (float)info->low, (float)info->high, info->format, 0);
    ImGui_PopStyleColor();
    if (zero != NULL) {
        const ImVec2 size = ImGui_CalcTextSize(zero);
        const ImVec2 place = {corner.x + (width - size.x) / 2, corner.y + ImGui_GetStyle()->FramePadding.y};
        ImDrawList_AddText(ImGui_GetWindowDrawList(), place, ImGui_GetColorU32(ImGuiCol_Text), zero);
    }
    const bool active = ImGui_IsItemActive();
    if (active && dragged == 0 && ImGui_IsMouseDragging(ImGuiMouseButton_Left, -1) && !io->WantTextInput) {
        hides = SDL_GetKeyboardFocus();
        dragged = SDL_SetWindowRelativeMouseMode(hides, true) ? own : 0;
        SDL_GetRelativeMouseState(NULL, NULL);
    }
    typed = active && io->WantTextInput ? own : typed == own ? 0 : typed;
    if (ImGui_IsItemHovered(0) && typed != own) {
        ImGui_SetMouseCursor(ImGuiMouseCursor_TextInput);
    }
    // A typed number can be anything.
    const double next = SDL_clamp((double)(info->decimals ? number : SDL_roundf(number)), info->low, info->high);
    changed = changed && next != *value;
    *value = changed ? next : *value;
    return changed;
}
