// SPDX-License-Identifier: GPL-3.0-or-later
#include "windows.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

static const char *const names[WINDOW_COUNT] = {"Nodes", "Picture", "Animation", "Palette", "Variations",
    "Inspector", "Help"};
static const bool at_first[WINDOW_COUNT] = {true, true, true, false, false, true, false};

static bool open[WINDOW_COUNT];
static bool resets;

// The window that comes to the front, or WINDOW_COUNT.
static WindowKind brought = WINDOW_COUNT;

// How wide each window was in the last frame.
static float widths[WINDOW_COUNT];

// How wide the picture is without painting and with it, or 0 at first.
static float picture_widths[2];
static bool painting;

// The layout for the next frame, or NULL. Belongs to us.
static char *next_layout;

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
    "  DockNode ID=0x00000002 Parent=0x00000001 SizeRef=1600,700 Split=X\n"
    "    DockNode ID=0x00000005 Parent=0x00000002 SizeRef=1290,740 Split=X\n"
    "      DockNode ID=0x00000004 Parent=0x00000005 SizeRef=780,740 CentralNode=1\n"
    "      DockNode ID=0x00000006 Parent=0x00000005 SizeRef=510,740\n"
    "    DockNode ID=0x00000009 Parent=0x00000002 SizeRef=310,740 Split=Y\n"
    "      DockNode ID=0x00000007 Parent=0x00000009 SizeRef=310,440\n"
    "      DockNode ID=0x00000008 Parent=0x00000009 SizeRef=310,300\n"
    "  DockNode ID=0x00000003 Parent=0x00000001 SizeRef=1600,170\n";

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

// Finds the line of the area that a window is in. Returns NULL if the window is on its own.
static const char *find_area(const char *layout, WindowKind window, unsigned *parent)
{
    char wanted[64];
    unsigned id = 0;
    SDL_snprintf(wanted, sizeof(wanted), "[Window][%s]", names[window]);
    const char *place = SDL_strstr(layout, wanted), *end = place != NULL ? SDL_strstr(place, "\n\n") : NULL;
    const char *dock = place != NULL ? SDL_strstr(place, "DockId=0x") : NULL;
    if (dock == NULL || end == NULL || dock > end || SDL_sscanf(dock, "DockId=0x%x", &id) != 1) {
        return NULL;
    }
    SDL_snprintf(wanted, sizeof(wanted), " ID=0x%08X Parent=", id);
    const char *area = SDL_strstr(layout, wanted);
    return area != NULL && SDL_sscanf(area + SDL_strlen(wanted), "0x%x", parent) == 1 ? area : NULL;
}

// Gives the layout of now, but with this width for the picture if it is next to the nodes. With 0, nothing changes.
// The caller must free it with SDL_free.
static char *write_layout(int width)
{
    const char *now = ImGui_SaveIniSettingsToMemory(NULL);
    unsigned nodes = 0, picture = 1;
    const char *area = find_area(now, WINDOW_PICTURE, &picture);
    if (width == 0 || area == NULL || find_area(now, WINDOW_NODES, &nodes) == NULL || nodes != picture) {
        return SDL_strdup(now);
    }
    char wanted[32], *text = NULL;
    SDL_snprintf(wanted, sizeof(wanted), " ID=0x%08X ", picture);
    const char *both = SDL_strstr(now, wanted), *size = SDL_strstr(area, "SizeRef="), *rest = SDL_strchr(size, ',');
    const char *split = both != NULL ? SDL_strstr(both, "Split=X") : NULL;
    if (split == NULL || split > SDL_strchr(both, '\n') || rest == NULL) {
        return SDL_strdup(now);
    }
    SDL_asprintf(&text, "%.*sSizeRef=%d%s", (int)(size - now), now, width, rest);
    return text;
}

bool windows_let_paint(bool paints)
{
    static Uint64 since;
    if (paints == painting || ImGui_IsAnyMouseDown()) {
        since = SDL_GetTicks();
        return false;
    }
    // Long enough for a double-click.
    if (SDL_GetTicks() - since < 350) {
        return true;
    }
    const float both = widths[WINDOW_NODES] + widths[WINDOW_PICTURE];
    picture_widths[painting] = widths[WINDOW_PICTURE];
    painting = paints;
    const float wanted = picture_widths[painting] > 0 ? picture_widths[painting] : 0.62f * both;
    SDL_free(next_layout);
    next_layout = write_layout((int)SDL_min(wanted, 0.8f * both));
    return true;
}

void windows_stop(void)
{
    char *path = find_file(), *text = NULL, flags[WINDOW_COUNT + 1] = "";
    char *layout = write_layout(painting ? (int)picture_widths[0] : 0);
    for (int i = 0; i < WINDOW_COUNT; i++) {
        flags[i] = open[i] ? '1' : '0';
    }
    if (layout != NULL) {
        SDL_asprintf(&text, ";open %s\n%s", flags, layout);
    }
    SDL_free(layout);
    SDL_free(next_layout);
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
        resets = painting = false;
        SDL_zeroa(picture_widths);
    } else if (next_layout != NULL) {
        ImGui_LoadIniSettingsFromMemory(next_layout, 0);
    }
    SDL_free(next_layout);
    next_layout = NULL;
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

void windows_bring(WindowKind window)
{
    open[window] = true;
    brought = window;
}

bool windows_begin(WindowKind window)
{
    if (!open[window]) {
        return false;
    }
    if (brought == window) {
        ImGui_SetNextWindowFocus();
        brought = WINDOW_COUNT;
    }
    // Only for a window that isn't in a place with the others. The help begins like that.
    const float size = ImGui_GetFontSize();
    ImGui_SetNextWindowSize(window == WINDOW_HELP ? (ImVec2){size * 40, size * 34} : (ImVec2){size * 24, size * 18},
        ImGuiCond_FirstUseEver);
    if (window == WINDOW_HELP) {
        // At the right, so that the nodes stay visible.
        const ImGuiViewport *screen = ImGui_GetMainViewport();
        ImGui_SetNextWindowPos((ImVec2){SDL_max(0, screen->WorkSize.x - size * 41), screen->WorkPos.y + size * 2},
            ImGuiCond_FirstUseEver);
    }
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
    widths[window] = ImGui_GetWindowWidth();
    if (!visible) {
        ImGui_End();
    }
    return visible;
}

void windows_end(void)
{
    ImGui_End();
}
