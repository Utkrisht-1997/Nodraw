// SPDX-License-Identifier: GPL-3.0-or-later
#include "open.h"

#include "read.h"

// Far more than 256 nodes need. It stops us from loading a film by mistake.
#define MAX_FILE_SIZE 1000000

// This can run on another thread, so it only passes the answer on.
static void SDLCALL send_answer(void *data, const char *const *paths, int filter)
{
    (void)data;
    (void)filter;
    if (paths != NULL && paths[0] != NULL) {
        SDL_Event event = {.type = SDL_EVENT_USER};
        event.user.data1 = SDL_strdup(paths[0]);
        SDL_PushEvent(&event);
    }
}

void open_ask(SDL_Window *window)
{
    static const SDL_DialogFileFilter filters[] = {{"Text files", "txt"}, {"All files", "*"}};
    SDL_ShowOpenFileDialog(send_answer, NULL, window, filters, SDL_arraysize(filters), NULL, false);
}

const char *open_file_name(const char *path)
{
    const char *name = path;
    for (const char *next = path; *next != '\0'; next++) {
        if (*next == '/' || *next == '\\') {
            name = next + 1;
        }
    }
    return name;
}

bool open_graph(const char *path, Graph *graph)
{
    const char *name = open_file_name(path);
    SDL_PathInfo info;
    const bool usable = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE && info.size <= MAX_FILE_SIZE;
    char *text = usable ? SDL_LoadFile(path, NULL) : NULL;
    if (text == NULL) {
        return SDL_SetError("%s can't be opened, or it is too big.", name);
    }

    // Some editors put this invisible mark at the start of a file.
    const char *mark = "\xEF\xBB\xBF";
    const size_t skip = SDL_strncmp(text, mark, 3) == 0 ? 3 : 0;
    ReadError error;
    const bool read = graph_read(graph, text + skip, 0, &error);
    SDL_free(text);
    if (!read) {
        return SDL_SetError("%s, line %d: %s", name, error.line, error.message);
    }
    const int output = graph_output(graph);
    if (output == NO_NODE || output != graph->count - 1) {
        return SDL_SetError("%s: the last node must be Output, or make an image like Color or Outline.", name);
    }
    return true;
}
