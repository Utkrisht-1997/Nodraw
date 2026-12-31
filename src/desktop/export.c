// SPDX-License-Identifier: GPL-3.0-or-later
#include "export.h"

#include "open.h"

#include <dcimgui.h>

void export_open(Export *export, const char *file)
{
    static bool first = true;
    for (int i = 0; i < EXPORT_COUNT && first; i++) {
        export->wanted[i] = true;
    }
    first = false;
    const char *name = open_file_name(file);
    SDL_strlcpy(export->name, name, sizeof(export->name));
    // Next to the drawing, if that has been saved.
    if (export->folder == NULL && name != file) {
        SDL_asprintf(&export->folder, "%.*s", (int)(name - file), file);
    }
    export->opens = true;
}

// A name with a slash would end up in another folder.
static bool is_file_name(const char *name)
{
    return name[0] != '\0' && name[0] != '.' && SDL_strpbrk(name, "/\\:*?\"<>|") == NULL;
}

// The last part of a long path, because its beginning is mostly the same.
static const char *find_end(const char *path)
{
    const size_t length = SDL_strlen(path), most = 32;
    path += length > most ? length - most : 0;
    // Not in the middle of a letter that has several bytes.
    while (((unsigned char)*path & 0xC0) == 0x80) {
        path++;
    }
    return path;
}

static void show_parts(Export *export, const Graph *graph, int result)
{
    // The scene for Godot shows these five.
    const bool needed = export->wanted[EXPORT_GODOT] && export_part(graph, result, EXPORT_COLORS).name != NULL;
    const float right = ImGui_GetFontSize() * 13;
    for (int i = 0; i < EXPORT_COUNT; i++) {
        const ExportInfo info = export_part(graph, result, (ExportPart)i);
        if (info.name == NULL) {
            continue;
        }
        const bool fixed = needed && i >= EXPORT_COLORS && i <= EXPORT_SHADES;
        bool ticked = export->wanted[i] || fixed;
        ImGui_BeginDisabled(fixed);
        if (ImGui_Checkbox(info.name, &ticked)) {
            export->wanted[i] = ticked;
        }
        ImGui_EndDisabled();
        ImGui_SetItemTooltip("%s", info.purpose);
        ImGui_SameLineEx(right, 0);
        ImGui_TextDisabled("%s%s", export->name, info.ending);
    }
}

ExportChoice export_show(Export *export, const Graph *graph, int result)
{
    if (export->opens) {
        ImGui_OpenPopup("Export", 0);
        export->opens = false;
    }
    ExportChoice choice = EXPORT_NOTHING;
    const ImGuiViewport *view = ImGui_GetMainViewport();
    const ImVec2 middle = {view->WorkPos.x + view->WorkSize.x / 2, view->WorkPos.y + view->WorkSize.y / 2};
    ImGui_SetNextWindowPosEx(middle, ImGuiCond_Appearing, (ImVec2){0.5f, 0.5f});
    if (!ImGui_BeginPopupModal("Export", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        return choice;
    }
    show_parts(export, graph, result);
    ImGui_Separator();
    ImGui_SetNextItemWidth(ImGui_GetFontSize() * 16);
    ImGui_InputText("Name", export->name, sizeof(export->name), 0);
    const bool chosen = export->folder != NULL;
    const char *label = chosen ? find_end(export->folder) : "Choose a folder...";
    if (ImGui_ButtonEx(label, (ImVec2){ImGui_GetFontSize() * 16, 0})) {
        choice = EXPORT_ASKS_FOLDER;
    }
    ImGui_SetItemTooltip("%s", chosen ? export->folder : "For example a folder of your Godot project");
    ImGui_SameLine();
    ImGui_TextUnformatted("Folder");
    bool any = false;
    for (int i = 0; i < EXPORT_COUNT; i++) {
        any = any || (export->wanted[i] && export_part(graph, result, (ExportPart)i).name != NULL);
    }
    ImGui_BeginDisabled(!chosen || !any || !is_file_name(export->name));
    if (ImGui_Button("Export")) {
        choice = EXPORT_STARTS;
        ImGui_CloseCurrentPopup();
    }
    ImGui_EndDisabled();
    ImGui_SameLine();
    if (ImGui_Button("Cancel") || ImGui_IsKeyPressed(ImGuiKey_Escape)) {
        ImGui_CloseCurrentPopup();
    }
    ImGui_EndPopup();
    return choice;
}
