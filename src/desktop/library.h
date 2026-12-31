// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_LIBRARY_H
#define NODRAW_LIBRARY_H

#include <stdbool.h>

// Small texts that the user keeps for every drawing, each with a name. They are files in the folder for settings.
typedef enum {
    LIBRARY_PALETTES, // For Colorize.
    LIBRARY_COLORS,   // For the whole picture.
    LIBRARY_MATERIALS,
    LIBRARY_COUNT,
} Library;

// All names in the order of the alphabet, with NULL after the last one. They stay until something changes in here.
const char *const *library_names(Library library);

// Goes up with every change, so that somebody who keeps a copy knows when it is too old.
int library_version(void);

// The caller must free it with SDL_free. Returns NULL if it can't be read.
char *library_load(Library library, const char *name);

// Replaces the one with the same name. Returns false if the name has no letters or the file can't be written.
bool library_save(Library library, const char *name, const char *text);
bool library_remove(Library library, const char *name);

#endif
