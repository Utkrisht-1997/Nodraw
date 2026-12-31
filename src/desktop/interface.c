// SPDX-License-Identifier: GPL-3.0-or-later
#include "interface.h"

#include "number.h"
#include "windows.h"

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
    // Otherwise it would leave a settings file wherever Nodraw is started. See windows.c.
    ImGui_GetIO()->IniFilename = NULL;
    ImGui_GetIO()->ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    // A drag inside of a window is for the nodes or the picture.
    ImGui_GetIO()->ConfigWindowsMoveFromTitleBarOnly = true;
    // A click on a number without moving the mouse lets the user type.
    ImGui_GetIO()->ConfigDragClickToInputText = true;
    windows_start();

    // SDL's software renderer leaves gaps in ready-made round corners.
    ImGui_GetIO()->Fonts->Flags |= ImFontAtlasFlags_NoBakedRoundCorners;
    use_font();

    ImGuiStyle *style = ImGui_GetStyle();
    style->FrameRounding = 4;
    style->GrabRounding = 4;
    style->FramePadding = (ImVec2){8, 4};
    // The menu View has all windows already.
    style->WindowMenuButtonPosition = ImGuiDir_None;
    // Behind the export window.
    style->Colors[ImGuiCol_ModalWindowDimBg] = (ImVec4){0, 0, 0, 0.5f};
    // Dark bars, so that only the names of the windows stand out.
    const ImVec4 bar = {0.1f, 0.106f, 0.13f, 1}, tab = {0.17f, 0.18f, 0.22f, 1};
    const ImGuiCol bars[] = {ImGuiCol_TitleBg, ImGuiCol_TitleBgActive, ImGuiCol_Tab, ImGuiCol_TabDimmed};
    for (int i = 0; i < 4; i++) {
        style->Colors[bars[i]] = bar;
    }
    style->Colors[ImGuiCol_TabSelected] = style->Colors[ImGuiCol_TabDimmedSelected] = tab;
    style->Colors[ImGuiCol_TabDimmedSelectedOverline] = style->Colors[ImGuiCol_TabSelectedOverline];
    style->DockingNodeHasCloseButton = false;
    // Dark enough to read a number on it.
    style->Colors[ImGuiCol_SliderGrab] = (ImVec4){0.19f, 0.35f, 0.59f, 1};
    // Follows the text size chosen in Windows, for example 150%.
    const float scale = SDL_GetWindowDisplayScale(window) / SDL_GetWindowPixelDensity(window);
    ImGuiStyle_ScaleAllSizes(style, scale);
    style->FontScaleDpi = scale;

    return cImGui_ImplSDL3_InitForSDLRenderer(window, renderer) && cImGui_ImplSDLRenderer3_Init(renderer);
}

void interface_stop(void)
{
    windows_stop();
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
    windows_prepare();
    ImGui_NewFrame();
    number_let_go();
}

void interface_draw(SDL_Renderer *renderer)
{
    ImGui_Render();
    cImGui_ImplSDLRenderer3_RenderDrawData(ImGui_GetDrawData(), renderer);
}
