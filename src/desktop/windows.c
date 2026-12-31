// SPDX-License-Identifier: GPL-3.0-or-later
#include "windows.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

static const char *const names[WINDOW_COUNT] = {"Nodes", "Picture", "Animation", "Palette", "Variations",
    "Inspector"};
static const bool at_first[WINDOW_COUNT] = {true, true, true, false, false, true};

static bool open[WINDOW_COUNT];
static bool resets;

// In the format of the library. The numbers of the nodes are ours, and only the relation of the sizes matters.
static const char *const first_layout =
    "[Window][Nodes]\nDockId=0x00000004,0\n"
    "[Window][Variations]\nDockId=0x00000004,1\n"
    "[Window][Picture]\nDockId=0x00000006,0\n"
    "[Window][Inspector]\nDockId=0x00000007,0\n"
    "[Window][Palette]\nDockId=0x00000008,0\n"
    "[Window][Animation]\nDockId=0x00000003,0\n"
    "[Docking][Data]\n"
    "DockSpace ID=0x00000001 Window=0x1BBC0F80 Pos=0,30 Size=1600,870 Split=Y\n"
    "  DockNode ID=0x00000002 Parent=0x00000001 SizeRef=1600,740 Split=X\n"
    "    DockNode ID=0x00000005 Parent=0x00000002 SizeRef=1290,740 Split=X\n"
    "      DockNode ID=0x00000004 Parent=0x00000005 SizeRef=780,740 CentralNode=1\n"
    "      DockNode ID=0x00000006 Parent=0x00000005 SizeRef=510,740\n"
    "    DockNode ID=0x00000009 Parent=0x00000002 SizeRef=310,740 Split=Y\n"
    "      DockNode ID=0x00000007 Parent=0x00000009 SizeRef=310,440\n"
    "      DockNode ID=0x00000008 Parent=0x00000009 SizeRef=310,300\n"
    "  DockNode ID=0x00000003 Parent=0x00000001 SizeRef=1600,130\n";

// The caller must free it with SDL_free.
static char *find_file(void)
{
    char *folder = SDL_GetPrefPath("Nodraw", "Nodraw"), *path = NULL;
    if (folder != NULL) {
        SDL_asprintf(&path, "%swindows.ini", folder);
    }
    SDL_free(folder);
    return path;
}

static void use_first_layout(void)
{
    ImGui_LoadIniSettingsFromMemory(first_layout, 0);
    SDL_memcpy(open, at_first, sizeof(open));
}

void windows_start(void)
{
    char *path = find_file(), *text = path != NULL ? SDL_LoadFile(path, NULL) : NULL;
    use_first_layout();
    // The library skips the first line, because it begins like a note. An older one with fewer windows is shorter.
    if (text != NULL && SDL_strncmp(text, ";open ", 6) == 0 && SDL_strchr(text, '\n') == text + 6 + WINDOW_COUNT) {
        for (int i = 0; i < WINDOW_COUNT; i++) {
            open[i] = text[6 + i] == '1';
        }
        ImGui_LoadIniSettingsFromMemory(text, 0);
    }
    SDL_free(text);
    SDL_free(path);
}

void windows_stop(void)
{
    char *path = find_file(), *text = NULL, flags[WINDOW_COUNT + 1] = "";
    for (int i = 0; i < WINDOW_COUNT; i++) {
        flags[i] = open[i] ? '1' : '0';
    }
    SDL_asprintf(&text, ";open %s\n%s", flags, ImGui_SaveIniSettingsToMemory(NULL));
    // Without it, the windows are only in their first places again.
    if (path != NULL && text != NULL) {
        SDL_SaveFile(path, text, SDL_strlen(text));
    }
    SDL_free(text);
    SDL_free(path);
}

void windows_reset(void)
{
    resets = true;
}

void windows_prepare(void)
{
    if (resets) {
        use_first_layout();
        resets = false;
    }
}

void windows_show_space(void)
{
    // Always the same number, so that a saved layout still fits.
    ImGui_DockSpaceOverViewportEx(1, ImGui_GetMainViewport(), 0, NULL);
}

const char *windows_name(WindowKind window)
{
    return names[window];
}

bool windows_is_open(WindowKind window)
{
    return open[window];
}

void windows_set_open(WindowKind window, bool is_open)
{
    open[window] = is_open;
}

bool windows_begin(WindowKind window)
{
    if (!open[window]) {
        return false;
    }
    // Only for a window that was dragged out of the others.
    const float size = ImGui_GetFontSize();
    ImGui_SetNextWindowSize((ImVec2){size * 24, size * 18}, ImGuiCond_FirstUseEver);
    // The wheel zooms the nodes and the picture.
    const bool zooms = window == WINDOW_NODES || window == WINDOW_PICTURE;
    ImGui_PushStyleVarImVec2(ImGuiStyleVar_WindowPadding,
        window == WINDOW_NODES ? (ImVec2){0, 0} : ImGui_GetStyle()->WindowPadding);
    // Darker, so that the boxes stand out.
    ImGui_PushStyleColorImVec4(ImGuiCol_WindowBg, window == WINDOW_NODES ? (ImVec4){0.1f, 0.1f, 0.125f, 1}
            : *ImGui_GetStyleColorVec4(ImGuiCol_WindowBg));
    const bool visible = ImGui_Begin(names[window], &open[window],
        zooms ? ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar : 0);
    ImGui_PopStyleColor();
    ImGui_PopStyleVar();
    if (!visible) {
        ImGui_End();
    }
    return visible;
}

void windows_end(void)
{
    ImGui_End();
}
