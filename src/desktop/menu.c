// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu.h"

#include "examples.h"
#include "number.h"
#include "open.h"
#include "recent.h"
#include "windows.h"

#include <dcimgui.h>

// Key is the letter that is pressed together with Ctrl, or 0.
typedef struct {
    const char *menu, *name, *shortcut;
    SDL_Keycode key;
    bool shift, line_after;
} Entry;

// In the order of the menus.
static const Entry entries[COMMAND_COUNT] = {
    [COMMAND_NEW] = {"File", "New", "Ctrl+N", SDLK_N, false, false},
    [COMMAND_OPEN] = {"File", "Open...", "Ctrl+O", SDLK_O, false, false},
    [COMMAND_IMPORT] = {"File", "Import as a node...", "Ctrl+I", SDLK_I, false, true},
    [COMMAND_SAVE] = {"File", "Save", "Ctrl+S", SDLK_S, false, false},
    [COMMAND_SAVE_AS] = {"File", "Save as...", "Ctrl+Shift+S", SDLK_S, true, true},
    [COMMAND_EXPORT] = {"File", "Export...", "Ctrl+E", SDLK_E, false, false},
    [COMMAND_EXPORT_LAYERS] = {"File", "Export layers...", NULL, 0, false, true},
    [COMMAND_QUIT] = {"File", "Quit", "Ctrl+Q", SDLK_Q, false, false},
    [COMMAND_UNDO] = {"Edit", "Undo", "Ctrl+Z", SDLK_Z, false, false},
    [COMMAND_REDO] = {"Edit", "Redo", "Ctrl+Y", SDLK_Y, false, true},
    [COMMAND_RESET] = {"Edit", "Undo everything", NULL, 0, false, false},
    [COMMAND_HELP] = {"Help", "Search the help", NULL, 0, false, false},
    [COMMAND_NODE_HELP] = {"Help", "Help for the selected node", "F1", 0, false, true},
    [COMMAND_FIRST_STEPS] = {"Help", "First steps", NULL, 0, false, false},
    [COMMAND_KEYS] = {"Help", "Mouse and keys", NULL, 0, false, false},
};

static bool is_possible(Command command, MenuState state)
{
    return (command != COMMAND_UNDO || state.can_undo) && (command != COMMAND_REDO || state.can_redo);
}

static void show_view(bool *small_pictures, int *brightness)
{
    for (int i = 0; i < WINDOW_COUNT; i++) {
        const bool open = windows_is_open((WindowKind)i);
        if (ImGui_MenuItemEx(windows_name((WindowKind)i), NULL, open, true)) {
            windows_set_open((WindowKind)i, !open);
        }
    }
    ImGui_Separator();
    if (ImGui_MenuItem("Reset the windows")) {
        windows_reset();
    }
    ImGui_Separator();
    if (ImGui_MenuItemEx("Small pictures in nodes", NULL, *small_pictures, true)) {
        *small_pictures = !*small_pictures;
    }
    ImGui_SetNextItemWidth(ImGui_GetFontSize() * 7);
    double number = *brightness;
    show_number("##background", &(NumberInfo){0, 239, 239, "%.0f", NULL, false}, &number);
    *brightness = (int)number;
    ImGui_SameLine();
    ImGui_TextUnformatted("Background");
}

static void show_examples(const char **file)
{
    static char path[64];
    if (!ImGui_BeginMenu("New from an example")) {
        return;
    }
    for (int i = 0; examples[i].name != NULL; i++) {
        if (ImGui_MenuItem(examples[i].name)) {
            SDL_snprintf(path, sizeof(path), "%s%s", EXAMPLE_PATH, examples[i].name);
            *file = path;
        }
        if (examples[i].line_after) {
            ImGui_Separator();
        }
    }
    ImGui_EndMenu();
}

static void show_recent(const char **file)
{
    if (!ImGui_BeginMenuEx("Open recent", recent_get(0) != NULL)) {
        return;
    }
    for (int i = 0; recent_get(i) != NULL; i++) {
        // Files in different folders can have the same name.
        ImGui_PushIDInt(i);
        if (ImGui_MenuItem(open_file_name(recent_get(i)))) {
            *file = recent_get(i);
        }
        ImGui_SetItemTooltip("%s", recent_get(i));
        ImGui_PopID();
    }
    ImGui_Separator();
    if (ImGui_MenuItem("Forget these")) {
        recent_clear();
    }
    ImGui_EndMenu();
}

Command menu_show(MenuState state, bool *small_pictures, int *brightness, const char **file)
{
    static const char *const menus[] = {"File", "Edit", "View", "Help"};
    Command chosen = COMMAND_NONE;
    if (!ImGui_BeginMainMenuBar()) {
        return chosen;
    }
    for (int i = 0; i < (int)SDL_arraysize(menus); i++) {
        if (!ImGui_BeginMenu(menus[i])) {
            continue;
        }
        for (int j = COMMAND_NONE + 1; j < COMMAND_COUNT; j++) {
            const Entry *entry = &entries[j];
            if (SDL_strcmp(entry->menu, menus[i]) != 0) {
                continue;
            }
            if (ImGui_MenuItemEx(entry->name, entry->shortcut, false, is_possible((Command)j, state))) {
                chosen = (Command)j;
            }
            if (j == COMMAND_NEW) {
                show_examples(file);
            }
            if (j == COMMAND_OPEN) {
                show_recent(file);
            }
            if (entry->line_after) {
                ImGui_Separator();
            }
        }
        if (i == 2) {
            show_view(small_pictures, brightness);
        }
        if (ImGui_IsKeyPressed(ImGuiKey_Escape)) {
            ImGui_CloseCurrentPopup();
        }
        ImGui_EndMenu();
    }
    ImGui_EndMainMenuBar();
    return chosen;
}

Command menu_find_key(const SDL_KeyboardEvent *key)
{
    const bool shift = (key->mod & SDL_KMOD_SHIFT) != 0;
    if (key->key == SDLK_F1 && !key->repeat) {
        return COMMAND_NODE_HELP;
    }
    if ((key->mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) == 0) {
        return COMMAND_NONE;
    }
    // Many programs have this one too.
    if (key->key == SDLK_Z && shift) {
        return COMMAND_REDO;
    }
    for (int i = COMMAND_NONE + 1; i < COMMAND_COUNT; i++) {
        // Holding a key repeats only undo and redo.
        const bool allowed = !key->repeat || i == COMMAND_UNDO || i == COMMAND_REDO;
        if (entries[i].key != 0 && entries[i].key == key->key && entries[i].shift == shift && allowed) {
            return (Command)i;
        }
    }
    return COMMAND_NONE;
}
