// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_OPEN_H
#define NODRAW_OPEN_H

#include "graph.h"

#include <SDL3/SDL.h>

// Shows the system's window for choosing a file and returns at once. The answer
// comes later, as an SDL_EVENT_USER with the path in data1. Free it with SDL_free.
void open_ask(SDL_Window *window);

// Returns false if the file has no usable graph. SDL_GetError then says why.
bool open_graph(const char *path, Graph *graph);

// The part of a path after the last slash.
const char *open_file_name(const char *path);

#endif
