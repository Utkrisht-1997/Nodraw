// SPDX-License-Identifier: GPL-3.0-or-later
#include "palette.h"

#include "colors.h"
#include "library.h"
#include "open.h"

#include <dcimgui.h>

#define COLUMNS 8

typedef struct {
    const char *name;
    int count, colors[GRAPH_MAX_COLORS];
} NamedPalette;

static const NamedPalette ready[] = {
    {"Meadow", 16, {0x1B2632, 0x2F484E, 0x44745A, 0x6AA84F, 0xA9CF54, 0xF2E86D, 0x4A2F27, 0x8A5A3C, 0xC98F5A, 0xF0CF9A,
        0xB33E4C, 0xE8745A, 0x2F5D8C, 0x5A9FD4, 0xA8DCEC, 0xF7F4E6}},
    {"Autumn", 12, {0x2A1A22, 0x52283A, 0x8A3335, 0xC2542D, 0xE88A35, 0xF6C65B, 0xFBEEB8, 0x3A4032, 0x6B6B3A, 0xA39A4E,
        0x6E4A3A, 0xB58863}},
    {"Night", 12, {0x0D0F1E, 0x1A1F3D, 0x2B3566, 0x40559A, 0x5F86C4, 0x96BDE0, 0xDCECF5, 0x3A2350, 0x6B3A7A, 0xA85A9A,
        0xF0B35A, 0xFBE6A2}},
    {"Desert", 12, {0x2B1D2A, 0x5C3438, 0x96523F, 0xCB7F4A, 0xE8B06A, 0xF7DBA0, 0xFDF5DC, 0x3F5A5A, 0x6F9480, 0xB4C49A,
        0x3C6E9E, 0x8FC7DC}},
    {"Cave", 12, {0x14121C, 0x272436, 0x3F3B54, 0x5E5A78, 0x86839C, 0xB8B6C2, 0xE6E4E0, 0x2A4A58, 0x3F8A94, 0x7AD6C4,
        0x8A4A3A, 0xD98A4A}},
    {"Sea", 12, {0x0F1F36, 0x17395C, 0x1F5F86, 0x2F8FAE, 0x5CC3C8, 0xA8E8D8, 0xF2FBEC, 0x5A3A3C, 0xA06A52, 0xDCAE7C,
        0xF6E0B0, 0xE2594E}},
    {"Candy", 12, {0x3A2140, 0x6E3A6E, 0xB0508C, 0xEE7BA8, 0xFBB8C8, 0xFFF0EE, 0x3F5FAE, 0x66A5E8, 0xA8E4F0, 0x4FB58A,
        0xA6E69A, 0xFDF0A0}},
    {"Lava", 12, {0x160C14, 0x32141F, 0x5E1A22, 0x962A22, 0xD2492A, 0xF27F36, 0xFCBC58, 0xFFF0B4, 0x2E2A34, 0x524C58,
        0x807884, 0xB8B0B4}},
    {"Four greens", 4, {0x1A2B1E, 0x3D5C3A, 0x7D9A4A, 0xC3D68A}},
    {"Grays", 8, {0x0E0E10, 0x2A2A2E, 0x48484E, 0x6A6A70, 0x8E8E94, 0xB2B2B6, 0xD6D6D8, 0xF6F6F6}},
    {"Many", 32, {0x14121C, 0x2F2B3F, 0x524C66, 0x8A8799, 0xC5CDD6, 0xF7F4E6, 0x3A2028, 0x6B3A36, 0xA0603F, 0xD18F56,
        0xF0C890, 0x5E1A2E, 0xA83246, 0xE0584A, 0xF28A58, 0xF6C65B, 0xFBEEA0, 0x1F3A3C, 0x2F6448, 0x55984C,
        0x9ACB5A, 0x1C3558, 0x2F5D9C, 0x4F96D4, 0x92D2EE, 0x3A2452, 0x6F3F86, 0xB0609E, 0xEE94B4, 0x2A7A80,
        0x58BCA8, 0xB8ECC4}},
};

// Shows it in one row, and returns true if the user clicks on it.
static bool show_named(const NamedPalette *palette, const Graph *graph)
{
    const bool used = palette->count == graph->color_count
        && SDL_memcmp(palette->colors, graph->colors, (size_t)palette->count * sizeof(int)) == 0;
    const float left = ImGui_GetCursorScreenPos().x + ImGui_GetFontSize() * 7, high = ImGui_GetFrameHeight();
    const float right = ImGui_GetCursorScreenPos().x + ImGui_GetContentRegionAvail().x;
    ImGui_PushStyleVarImVec2(ImGuiStyleVar_SelectableTextAlign, (ImVec2){0, 0.5f});
    const bool clicked = ImGui_SelectableEx(palette->name, used, 0, (ImVec2){0, high});
    ImGui_PopStyleVar();
    const ImVec2 corner = ImGui_GetItemRectMin();
    const float wide = SDL_min((right - left) / (float)palette->count, high);
    for (int i = 0; i < palette->count && wide > 0; i++) {
        const int color = palette->colors[i];
        ImDrawList_AddRectFilled(ImGui_GetWindowDrawList(), (ImVec2){left + (float)i * wide, corner.y + 2},
            (ImVec2){left + (float)(i + 1) * wide, corner.y + high - 2},
            IM_COL32(color / 65536, color / 256 % 256, color % 256, 255));
    }
    return clicked;
}

// Reads those of the user again if something has changed. The names belong to the library.
static const NamedPalette *find_own(int *count)
{
    static NamedPalette *own;
    static int read_count, version = -1;
    const char *const *names = library_names(LIBRARY_COLORS);
    if (version != library_version()) {
        // Too big for the stack on Windows.
        static Graph other;
        version = library_version();
        read_count = 0;
        for (int i = 0; names[i] != NULL; i++) {
            NamedPalette *more = SDL_realloc(own, (size_t)(read_count + 1) * sizeof(NamedPalette));
            char *text = more != NULL ? library_load(LIBRARY_COLORS, names[i]) : NULL;
            own = more != NULL ? more : own;
            if (text != NULL && colors_read(&other, text)) {
                own[read_count] = (NamedPalette){names[i], other.color_count, {0}};
                SDL_memcpy(own[read_count++].colors, other.colors, sizeof(other.colors));
            }
            SDL_free(text);
        }
    }
    *count = read_count;
    return own;
}

static bool use_named(Graph *graph, const NamedPalette *palette)
{
    graph->color_count = palette->count;
    SDL_memcpy(graph->colors, palette->colors, sizeof(graph->colors));
    return true;
}

static bool show_all_named(Graph *graph)
{
    bool changed = false;
    int count;
    const NamedPalette *own = find_own(&count);
    const char *removed = NULL;
    ImGui_SeparatorText("My colors");
    for (int i = 0; i < count; i++) {
        ImGui_PushIDInt(i);
        changed = (show_named(&own[i], graph) && use_named(graph, &own[i])) || changed;
        if (ImGui_BeginPopupContextItem()) {
            removed = ImGui_MenuItem("Remove from my colors") ? own[i].name : removed;
            ImGui_EndPopup();
        }
        ImGui_PopID();
    }
    static char name[48];
    ImGui_SetNextItemWidth(ImGui_GetFontSize() * 9);
    ImGui_InputTextWithHint("##name", "Name", name, sizeof(name), 0);
    ImGui_SameLine();
    ImGui_BeginDisabled(name[0] == '\0' || graph->color_count == 0);
    if (ImGui_Button("Keep")) {
        char text[GRAPH_MAX_COLORS * 8];
        colors_write(graph, text, sizeof(text));
        if (library_save(LIBRARY_COLORS, name, text)) {
            name[0] = '\0';
        }
    }
    ImGui_EndDisabled();
    ImGui_SetItemTooltip("Keeps the colors above under this name, for all of your drawings");
    ImGui_SeparatorText("Ready colors");
    for (size_t i = 0; i < SDL_arraysize(ready); i++) {
        changed = (show_named(&ready[i], graph) && use_named(graph, &ready[i])) || changed;
    }
    if (removed != NULL) {
        library_remove(LIBRARY_COLORS, removed);
    }
    return changed;
}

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

static PaletteChange show_own_colors(SDL_Window *window, Graph *graph)
{
    PaletteChange change = PALETTE_SAME;
    // Most palettes have up to two rows. With the same height for all, the list below stays under the mouse.
    const float top = ImGui_GetCursorPosY();
    if (graph->color_count == 0) {
        ImGui_TextDisabled("Every color is allowed.");
    } else if (show_colors(graph)) {
        change = PALETTE_CHANGED;
    }
    ImGui_SetCursorPosY(SDL_max(ImGui_GetCursorPosY(), top + 2 * ImGui_GetFrameHeightWithSpacing()));
    if (ImGui_Button("Add color")) {
        // The same color can't be there twice, so each new one is a little brighter.
        for (int gray = 128; gray < 256 && !colors_add(graph, gray * 0x10101); gray++) {
        }
        change = PALETTE_CHANGED;
    }
    ImGui_SetItemTooltip("Adds a gray one. Click on it to change it");
    ImGui_SameLine();
    if (ImGui_Button("From picture")) {
        change = PALETTE_COLLECT;
    }
    ImGui_SetItemTooltip("Adds all colors that are in the picture now");
    if (ImGui_Button("Open...")) {
        colors_ask(window, ANSWER_COLORS);
    }
    ImGui_SetItemTooltip("A .hex file, with the only colors that your picture may have");
    ImGui_SameLine();
    ImGui_BeginDisabled(graph->color_count == 0);
    if (ImGui_Button("Save...")) {
        colors_ask(window, ANSWER_SAVE_COLORS);
    }
    ImGui_SameLine();
    if (ImGui_Button("Remove all")) {
        graph->color_count = 0;
        change = PALETTE_CHANGED;
    }
    ImGui_EndDisabled();
    return change;
}

PaletteChange palette_show(SDL_Window *window, Graph *graph)
{
    PaletteChange change = show_own_colors(window, graph);
    bool only = !graph->only_offered;
    if (ImGui_Checkbox("The picture has only these", &only)) {
        graph->only_offered = !only;
        change = PALETTE_CHANGED;
    }
    ImGui_SetItemTooltip("Without this, you only choose from them, and the shades between them stay");
    return show_all_named(graph) ? PALETTE_CHANGED : change;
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
