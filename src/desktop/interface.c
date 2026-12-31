// SPDX-License-Identifier: GPL-3.0-or-later
#include "interface.h"

#include <backends/dcimgui_impl_sdl3.h>
#include <backends/dcimgui_impl_sdlrenderer3.h>
#include <dcimgui.h>

// The Roboto font. CMake makes font.c from the font file.
extern const unsigned char font_data[];
extern const int font_size;

static void use_font(void)
{
    // Dear ImGui frees the copy when it stops.
    void *copy = ImGui_MemAlloc((size_t)font_size);
    SDL_memcpy(copy, font_data, (size_t)font_size);
    ImFontAtlas_AddFontFromMemoryTTF(ImGui_GetIO()->Fonts, copy, font_size, 0, NULL, NULL);
    ImGui_GetStyle()->FontSizeBase = 16;
}

bool interface_start(SDL_Window *window, SDL_Renderer *renderer)
{
    ImGui_CreateContext(NULL);
    // Otherwise it would leave a settings file wherever Nodraw is started.
    ImGui_GetIO()->IniFilename = NULL;

    // SDL's software renderer leaves gaps in ready-made round corners.
    ImGui_GetIO()->Fonts->Flags |= ImFontAtlasFlags_NoBakedRoundCorners;
    use_font();

    ImGuiStyle *style = ImGui_GetStyle();
    style->FrameRounding = 4;
    style->GrabRounding = 4;
    style->FramePadding = (ImVec2){8, 4};
    // Behind the export window.
    style->Colors[ImGuiCol_ModalWindowDimBg] = (ImVec4){0, 0, 0, 0.5f};
    // Without this, the panel's title turns black after a click on a node.
    style->Colors[ImGuiCol_TitleBg] = style->Colors[ImGuiCol_TitleBgActive];
    // Follows the text size chosen in Windows, for example 150%.
    const float scale = SDL_GetWindowDisplayScale(window) / SDL_GetWindowPixelDensity(window);
    ImGuiStyle_ScaleAllSizes(style, scale);
    style->FontScaleDpi = scale;

    return cImGui_ImplSDL3_InitForSDLRenderer(window, renderer) && cImGui_ImplSDLRenderer3_Init(renderer);
}

void interface_stop(void)
{
    cImGui_ImplSDLRenderer3_Shutdown();
    cImGui_ImplSDL3_Shutdown();
    ImGui_DestroyContext(NULL);
}

void interface_event(const SDL_Event *event)
{
    cImGui_ImplSDL3_ProcessEvent(event);
}

void interface_begin(void)
{
    cImGui_ImplSDLRenderer3_NewFrame();
    cImGui_ImplSDL3_NewFrame();
    ImGui_NewFrame();
}

void interface_draw(SDL_Renderer *renderer)
{
    ImGui_Render();
    cImGui_ImplSDLRenderer3_RenderDrawData(ImGui_GetDrawData(), renderer);
}
