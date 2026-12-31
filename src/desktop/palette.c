// SPDX-License-Identifier: GPL-3.0-or-later
#include "palette.h"

#include "colors.h"
#include "open.h"

#include <dcimgui.h>

#define COLUMNS 8

// Returns true if one of them has changed.
static bool show_colors(Graph *graph)
{
    bool changed = false;
    int removed = -1;
    for (int i = 0; i < graph->color_count; i++) {
        const int color = graph->colors[i];
        float parts[] = {(float)(color / 65536) / 255, (float)(color / 256 % 256) / 255, (float)(color % 256) / 255};
        ImGui_PushIDInt(i);
        if (i % COLUMNS > 0) {
            ImGui_SameLineEx(0, 2);
        }
        // The normal menu of a right click would be about other things.
        const ImGuiColorEditFlags look = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel
            | ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_DisplayHex;
        if (ImGui_ColorEdit3("##color", parts, look)) {
            graph->colors[i] = (int)(SDL_lroundf(parts[0] * 255) * 65536 + SDL_lroundf(parts[1] * 255) * 256
                + SDL_lroundf(parts[2] * 255));
            changed = true;
        }
        ImGui_SetItemTooltip("#%06x. Click to change it, right-click to remove it", (unsigned)color);
        if (ImGui_IsItemClickedEx(ImGuiMouseButton_Right)) {
            removed = i;
        }
        ImGui_PopID();
    }
    if (removed >= 0) {
        colors_remove(graph, removed);
    }
    return changed || removed >= 0;
}

PaletteChange palette_show(SDL_Window *window, Graph *graph)
{
    PaletteChange change = PALETTE_SAME;
    if (!ImGui_CollapsingHeader("Palette", 0)) {
        return change;
    }
    if (graph->color_count == 0) {
        ImGui_TextDisabled("Every color is allowed.");
    } else if (show_colors(graph)) {
        change = PALETTE_CHANGED;
    }
    if (ImGui_Button("Open palette...")) {
        colors_ask(window, ANSWER_COLORS);
    }
    ImGui_SetItemTooltip("A .hex file, with the only colors that your picture may have");
    ImGui_SameLine();
    if (ImGui_Button("From picture")) {
        change = PALETTE_COLLECT;
    }
    ImGui_SetItemTooltip("Adds all colors that are in the picture now");
    if (graph->color_count == 0) {
        return change;
    }
    if (ImGui_Button("Save palette...")) {
        colors_ask(window, ANSWER_SAVE_COLORS);
    }
    ImGui_SameLine();
    if (ImGui_Button("Remove all")) {
        graph->color_count = 0;
        change = PALETTE_CHANGED;
    }
    return change;
}

bool palette_open(Graph *graph, const char *path)
{
    SDL_PathInfo info;
    const bool usable = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE && info.size <= 10000;
    char *text = usable ? SDL_LoadFile(path, NULL) : NULL;
    const bool read = text != NULL && colors_read(graph, text);
    SDL_free(text);
    return read || SDL_SetError("%s needs 1 to %d colors such as ff8800, one in each line.", open_file_name(path),
        GRAPH_MAX_COLORS);
}

bool palette_save(const Graph *graph, const char *path)
{
    char text[GRAPH_MAX_COLORS * 8], *full = NULL;
    const int length = colors_write(graph, text, sizeof(text));
    SDL_asprintf(&full, "%s%s", path, SDL_strchr(open_file_name(path), '.') != NULL ? "" : ".hex");
    const bool saved = full != NULL && SDL_SaveFile(full, text, (size_t)length);
    SDL_free(full);
    return saved;
}
