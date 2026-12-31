// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_EXPORT_H
#define NODRAW_EXPORT_H

#include "pictures.h"

// What the export window remembers. Folder is where the files go, or NULL. It is freed with SDL_free.
typedef struct {
    bool wanted[EXPORT_COUNT];
    char name[64];
    char *folder;
    bool opens;
} Export;

typedef enum { EXPORT_NOTHING, EXPORT_ASKS_FOLDER, EXPORT_STARTS } ExportChoice;

// Opens the window in the next frame. File is the path of the drawing without its ending, which gives the name, and
// also the folder if there is none yet.
void export_open(Export *export, const char *file);

// Shows the window as long as it is open. Returns what the user wants to do now.
ExportChoice export_show(Export *export, const Graph *graph, int result);

#endif
