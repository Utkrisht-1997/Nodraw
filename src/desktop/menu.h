// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_MENU_H
#define NODRAW_MENU_H

#include <SDL3/SDL.h>

// Everything the menu bar can do. Some have a key as well.
typedef enum {
    COMMAND_NONE,
    COMMAND_NEW,
    COMMAND_OPEN,
    COMMAND_SAVE,
    COMMAND_SAVE_AS,
    COMMAND_EXPORT,
    COMMAND_EXPORT_PICTURE,
    COMMAND_EXPORT_LAYERS,
    COMMAND_QUIT,
    COMMAND_UNDO,
    COMMAND_REDO,
    COMMAND_RESET,
    COMMAND_VARIATIONS,
    COMMAND_COUNT,
} Command;

// What the menu shows as possible, or as ticked.
typedef struct {
    bool can_undo, can_redo, variations;
} MenuState;

// Shows the menu bar at the top of the window. Returns what the user has chosen in it.
Command menu_show(MenuState state);

// Finds what this key does, or COMMAND_NONE.
Command menu_find_key(const SDL_KeyboardEvent *key);

#endif
