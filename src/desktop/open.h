// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_OPEN_H
#define NODRAW_OPEN_H

#include "graph.h"

#include <SDL3/SDL.h>

// Shows the system's window for choosing a file and returns at once. The answer
// comes later, as an SDL_EVENT_USER with the path in data1. Free it with SDL_free.
void open_ask(SDL_Window *window);

// The same for a new file or one that will be replaced. In its answer, code is 1. Name is what it suggests.
void save_ask(SDL_Window *window, const char *name);

// Adds .txt if the name has no ending. Returns the path that was used, which must be freed with SDL_free,
// or NULL if nothing was saved. SDL_GetError then says why.
char *save_graph(const char *path, const Graph *graph, const Graph *originals);

// Returns false if the file has no usable graph. SDL_GetError then says why.
// Ours is false for a file that a person wrote. It can have notes, which would be gone after saving.
bool open_graph(const char *path, Graph *graph, Graph *originals, bool *ours);

// The part of a path after the last slash.
const char *open_file_name(const char *path);

#endif
