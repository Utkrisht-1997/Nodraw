// SPDX-License-Identifier: GPL-3.0-or-later
#include "variations.h"

#include "picture.h"
#include "run.h"
#include "variation.h"

#include <dcimgui.h>

#define COLUMNS 4
#define ROWS (VARIATION_COUNT / COLUMNS)

void variations_clear(Variations *variations)
{
    for (int i = 0; i < VARIATION_COUNT; i++) {
        SDL_DestroyTexture(variations->pictures[i]);
        variations->pictures[i] = NULL;
    }
}

uint32_t variations_first(const Variations *variations)
{
    return (uint32_t)(variations->page * VARIATION_COUNT + 1);
}

static void make_next(Variations *variations, SDL_Renderer *renderer, const Graph *graph)
{
    int next = 0;
    while (next < VARIATION_COUNT && variations->pictures[next] != NULL) {
        next++;
    }
    // Too big for the stack on Windows.
    static Graph other;
    Image image;
    if (next == VARIATION_COUNT) {
        return;
    }
    other = *graph;
    variation_apply(&other, variations_first(variations) + (uint32_t)next);
    if (graph_run(&other, graph_output(&other), &image)) {
        variations->pictures[next] = make_texture(renderer, &image);
        image_free(&image);
    }
}

// Returns which one was clicked, or -1.
static int show_grid(const Variations *variations, int brightness)
{
    const float scale = ImGui_GetIO()->DisplayFramebufferScale.x, gap = ImGui_GetFontSize();
    const ImVec2 start = ImGui_GetCursorScreenPos(), room = ImGui_GetContentRegionAvail();
    const float width = room.x / COLUMNS - gap, height = room.y / ROWS - gap;
    int clicked = -1;
    for (int i = 0; i < VARIATION_COUNT; i++) {
        SDL_Texture *picture = variations->pictures[i];
        if (picture == NULL) {
            break;
        }
        const float fit = SDL_min(width * scale / (float)picture->w, height * scale / (float)picture->h);
        // Whole pixels of the screen, or the picture's pixels would get different sizes.
        const float zoom = (fit >= 1 ? SDL_floorf(fit) : 1 / SDL_ceilf(1 / SDL_max(fit, 0.01f))) / scale;
        const ImVec2 size = {(float)picture->w * zoom, (float)picture->h * zoom};
        const float left = SDL_floorf(start.x + (float)(i % COLUMNS) * (width + gap) + (width - size.x) / 2);
        const float top = SDL_floorf(start.y + (float)(i / COLUMNS) * (height + gap) + (height - size.y) / 2);
        draw_picture(picture, NULL, left, top, zoom, brightness);
        ImGui_SetCursorScreenPos((ImVec2){left, top});
        ImGui_PushIDInt(i);
        if (ImGui_InvisibleButton("picture", size, 0)) {
            clicked = i;
        }
        ImGui_PopID();
        if (ImGui_IsItemHovered(0)) {
            ImDrawList_AddRect(ImGui_GetWindowDrawList(), (ImVec2){left - 2, top - 2},
                (ImVec2){left + size.x + 2, top + size.y + 2}, IM_COL32(255, 255, 255, 255));
        }
    }
    return clicked;
}

Choice variations_show(Variations *variations, SDL_Renderer *renderer, const Graph *graph, float width, int brightness,
    uint32_t *seed)
{
    Choice choice = CHOICE_NONE;
    ImGui_SetNextWindowPos(ImGui_GetMainViewport()->WorkPos, ImGuiCond_Always);
    ImGui_SetNextWindowSize((ImVec2){width, ImGui_GetMainViewport()->WorkSize.y}, ImGuiCond_Always);
    ImGui_Begin("Variations", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    if (ImGui_Button("Back") || ImGui_IsKeyPressed(ImGuiKey_Escape)) {
        choice = CHOICE_CLOSE;
    }
    if (!variation_exists(graph)) {
        ImGui_Text("Nothing can vary yet. Right-click on a node, choose Vary, and tick some of its settings.");
        ImGui_End();
        return choice;
    }
    ImGui_SameLine();
    ImGui_BeginDisabled(variations->page == 0);
    const bool earlier = ImGui_Button("Earlier ones");
    ImGui_EndDisabled();
    ImGui_SameLine();
    if (ImGui_Button("Other ones") || earlier) {
        variations->page += earlier ? -1 : 1;
        variations_clear(variations);
    }
    ImGui_SameLine();
    if (ImGui_Button("Save all...")) {
        choice = CHOICE_SAVE;
    }
    ImGui_SameLine();
    ImGui_Text("Click on the one that you like");
    make_next(variations, renderer, graph);
    const int clicked = show_grid(variations, brightness);
    if (clicked >= 0) {
        *seed = variations_first(variations) + (uint32_t)clicked;
        choice = CHOICE_TAKE;
    }
    ImGui_End();
    return choice;
}
