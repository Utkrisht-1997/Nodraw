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

// Saves "sword_color.png", "sword_normal.png", "sword_height.png" and "sword_specular.png", for a game that has its
// own light. The rest is as in save_layers.
int save_light(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name);

// If the graph makes a panel or a button, saves how Godot has to stretch it, next to the picture that was just saved.
// Returns false if that isn't possible.
bool save_panel(const Graph *graph, const Image *image, Sheet sheet, const char *picture_path);

// Saves all letters in the look of this graph as a picture, and a .fnt file next to it. Returns the path of the
// picture, or NULL if something went wrong. Free it with SDL_free. Size is the font size that Godot needs.
char *save_font(const Graph *graph, int result, const char *path, int *size);

// Saves the variations from this seed on, as many as the window shows, as "sword_1.png" and so on. The rest is as in
// save_layers.
int save_variations(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name,
    uint32_t first);

#endif
