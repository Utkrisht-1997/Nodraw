// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_OPEN_H
#define NODRAW_OPEN_H

#include "graph.h"
#include "image.h"

#include <SDL3/SDL.h>

// What a file was chosen for.
typedef enum {
    ANSWER_OPEN,
    ANSWER_SAVE,
    ANSWER_LAYERS,
    ANSWER_FOLDER,
    ANSWER_VARIATIONS,
    ANSWER_COLORS,
    ANSWER_SAVE_COLORS,
    ANSWER_PAINTING,
    ANSWER_DRAWING,
    ANSWER_UPDATE,
    ANSWER_COUNT,
} Answer;

// Shows the system's window for choosing a file and returns at once. The answer comes later, as an SDL_EVENT_USER
// with an Answer in code and the path in data1. Free it with SDL_free.
void open_ask(SDL_Window *window, Answer answer);

// The same for a new file or one that will be replaced. Name is what it suggests.
void save_ask(SDL_Window *window, Answer answer, const char *name);

// The same for a PNG file that becomes a painting.
void painting_ask(SDL_Window *window);

// The same for a palette, to open or to save.
void colors_ask(SDL_Window *window, Answer answer);

// The same for a folder. It starts in this one, or wherever the system likes for NULL.
void folder_ask(SDL_Window *window, Answer answer, const char *folder);

// Adds .txt if the name has no ending. Returns the path that was used, which must be freed with SDL_free,
// or NULL if nothing was saved. SDL_GetError then says why.
char *save_graph(const char *path, const Graph *graph, const Graph *originals);

// The same for a PNG, but it adds .png if the name has any other ending, so that it can't replace a graph.
char *save_picture(const char *path, const Image *image);

// Path can also be that of an example. Returns false if the file has no usable graph. SDL_GetError then says why.
// Ours is false for a file that a person wrote. It can have notes, which would be gone after saving.
bool open_graph(const char *path, Graph *graph, Graph *originals, bool *ours);

// The part of a path after the last slash.
const char *open_file_name(const char *path);

// Makes a painting of a picture, with its middle in the middle. Returns its number, or -1 if that isn't possible.
// SDL_GetError then says why.
int open_painting(const char *path);

#endif
