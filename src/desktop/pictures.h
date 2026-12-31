// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PICTURES_H
#define NODRAW_PICTURES_H

#include "graph.h"
#include "sheet.h"

#include <SDL3/SDL.h>

// Saves every layer of the finished picture into this folder, as "sword_1_blade.png" if the name is "sword". Asks
// before it replaces files. Returns how many pictures were saved: 0 if the user said no, or -1 if something
// went wrong. SDL_GetError then says what.
int save_layers(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name);

// What can be exported from a drawing.
typedef enum {
    EXPORT_SHADED,
    EXPORT_COLORS,
    EXPORT_NORMALS,
    EXPORT_HEIGHTS,
    EXPORT_SHINE,
    EXPORT_SHADES,
    EXPORT_GODOT,
    EXPORT_COUNT,
} ExportPart;

typedef struct {
    const char *name, *ending, *purpose;
} ExportInfo;

// Describes this part for this graph. The name is NULL if there is no such part, because a font has no light, for
// example.
ExportInfo export_part(const Graph *graph, int result, ExportPart part);

// Saves all wanted parts that this graph has. Font_size is what Godot needs for a font, or else 0. The rest is as in
// save_layers.
int save_export(SDL_Window *window, const Graph *graph, int result, const bool wanted[EXPORT_COUNT],
    const char *folder, const char *name, int *font_size);

// Saves the variations from this seed on, as many as the window shows, as "sword_1.png" and so on. The rest is as in
// save_layers.
int save_variations(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name,
    uint32_t first);

#endif
