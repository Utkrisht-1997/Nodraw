// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_MENU_H
#define NODRAW_MENU_H

#include <SDL3/SDL.h>

// Everything the menu bar can do. Some have a key as well.
typedef enum {
    COMMAND_NONE,
    COMMAND_NEW,
    COMMAND_OPEN,
    COMMAND_IMPORT,
    COMMAND_SAVE,
    COMMAND_SAVE_AS,
    COMMAND_EXPORT,
    COMMAND_EXPORT_LAYERS,
    COMMAND_QUIT,
    COMMAND_UNDO,
    COMMAND_REDO,
    COMMAND_RESET,
    COMMAND_HELP,
    COMMAND_NODE_HELP,
    COMMAND_FIRST_STEPS,
    COMMAND_KEYS,
    COMMAND_COUNT,
} Command;

// What the menu shows as possible.
typedef struct {
    bool can_undo, can_redo;
} MenuState;

// Shows the menu bar at the top of the window. Returns what the user has chosen in it. The menu View changes the
// windows, whether nodes have small pictures, and the brightness behind the large one itself.
// File becomes the path of an example or of a recent file, if the user has chosen one.
Command menu_show(MenuState state, bool *small_pictures, int *brightness, const char **file);

// Finds what this key does, or COMMAND_NONE.
Command menu_find_key(const SDL_KeyboardEvent *key);

#endif
