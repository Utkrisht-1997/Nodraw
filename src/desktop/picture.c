// SPDX-License-Identifier: GPL-3.0-or-later
#include "picture.h"

#include <dcimgui.h>

SDL_Texture *make_texture(SDL_Renderer *renderer, const Image *image)
{
    SDL_Texture *texture = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, image->width, image->height);
    if (texture != NULL) {
        SDL_UpdateTexture(texture, NULL, image->pixels, image->width * (int)sizeof(Color));
    }
    return texture;
}

static SDL_Texture **dropped;
static int dropped_count, dropped_room;

void drop_texture(SDL_Texture *texture)
{
    if (texture == NULL) {
        return;
    }
    if (dropped_count == dropped_room) {
        const int room = dropped_room + 64;
        SDL_Texture **larger = SDL_realloc(dropped, (size_t)room * sizeof(*dropped));
        if (larger == NULL) {
            // A blink is better than keeping it forever.
            SDL_DestroyTexture(texture);
            return;
        }
        dropped = larger;
        dropped_room = room;
    }
    dropped[dropped_count++] = texture;
}

void free_dropped_textures(void)
{
    for (int i = 0; i < dropped_count; i++) {
        SDL_DestroyTexture(dropped[i]);
    }
    SDL_free(dropped);
    dropped = NULL;
    dropped_count = dropped_room = 0;
}

void draw_picture(SDL_Texture *picture, SDL_Texture *before, float left, float top, float zoom, int brightness)
{
    ImDrawList *list = ImGui_GetWindowDrawList();
    // Larger squares for a large picture, or there would be too many.
    const int size = SDL_max(4, SDL_max(picture->w, picture->h) / 32);
    for (int y = 0; y < picture->h; y += size) {
        for (int x = 0; x < picture->w; x += size) {
            const ImU32 grey = (ImU32)(brightness + ((x + y) / size % 2 == 0 ? 0 : 16));
            const ImVec2 from = {left + x * zoom, top + y * zoom};
            const ImVec2 to = {left + SDL_min(x + size, picture->w) * zoom, top + SDL_min(y + size, picture->h) * zoom};
            ImDrawList_AddRectFilled(list, from, to, 0xFF000000u | grey * 0x010101u);
        }
    }
    const ImTextureRef texture = {._TexID = (ImTextureID)(uintptr_t)picture};
    const ImVec2 end = {left + picture->w * zoom, top + picture->h * zoom};
    // Dear ImGui smooths all pictures, unless we switch that off around ours.
    const ImGuiPlatformIO *platform = ImGui_GetPlatformIO();
    if (zoom * ImGui_GetIO()->DisplayFramebufferScale.x >= 1) {
        ImDrawList_AddCallback(list, platform->DrawCallback_SetSamplerNearest);
    }
    if (before != NULL) {
        const ImTextureRef pale = {._TexID = (ImTextureID)(uintptr_t)before};
        ImDrawList_AddImageEx(list, pale, (ImVec2){left, top}, end, (ImVec2){0, 0}, (ImVec2){1, 1}, 0x60FFFFFFu);
    }
    ImDrawList_AddImage(list, texture, (ImVec2){left, top}, end);
    ImDrawList_AddCallback(list, platform->DrawCallback_SetSamplerLinear);
}

void draw_small_picture(SDL_Texture *picture, float left, float top, float width, float height)
{
    const float zoom = SDL_min(width / (float)picture->w, height / (float)picture->h);
    const float x = left + (width - (float)picture->w * zoom) / 2, y = top + (height - (float)picture->h * zoom) / 2;
    const ImTextureRef texture = {._TexID = (ImTextureID)(uintptr_t)picture};
    ImDrawList *list = ImGui_GetWindowDrawList();
    // If it is made smaller, it needs the smoothing, or some of its pixels would be missing.
    if (zoom >= 1) {
        ImDrawList_AddCallback(list, ImGui_GetPlatformIO()->DrawCallback_SetSamplerNearest);
    }
    ImDrawList_AddImage(list, texture, (ImVec2){x, y},
        (ImVec2){x + (float)picture->w * zoom, y + (float)picture->h * zoom});
    if (zoom >= 1) {
        ImDrawList_AddCallback(list, ImGui_GetPlatformIO()->DrawCallback_SetSamplerLinear);
    }
}
