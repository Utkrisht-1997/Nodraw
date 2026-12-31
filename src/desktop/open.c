// SPDX-License-Identifier: GPL-3.0-or-later
#include "open.h"

#include "read.h"
#include "write.h"

#include <stdlib.h>

// Far more than 256 nodes need. It stops us from loading a film by mistake.
#define MAX_FILE_SIZE 1000000

static const SDL_DialogFileFilter filters[] = {{"Text files", "txt"}, {"All files", "*"}};

// This can run on another thread, so it only passes the answer on. Data is NULL when opening.
static void SDLCALL send_answer(void *data, const char *const *paths, int filter)
{
    (void)filter;
    if (paths != NULL && paths[0] != NULL) {
        SDL_Event event = {.type = SDL_EVENT_USER};
        event.user.code = data != NULL;
        event.user.data1 = SDL_strdup(paths[0]);
        SDL_PushEvent(&event);
    }
}

void open_ask(SDL_Window *window)
{
    SDL_ShowOpenFileDialog(send_answer, NULL, window, filters, SDL_arraysize(filters), NULL, false);
}

void save_ask(SDL_Window *window, const char *name)
{
    SDL_ShowSaveFileDialog(send_answer, window, window, filters, SDL_arraysize(filters), name);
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

char *save_graph(const char *path, const Graph *graph, const Graph *originals)
{
    char *text = graph_write(graph, originals), *full = NULL, *unfinished = NULL;
    const bool has_ending = SDL_strchr(open_file_name(path), '.') != NULL;
    SDL_asprintf(&full, "%s%s", path, has_ending ? "" : ".txt");
    SDL_asprintf(&unfinished, "%s.unfinished", path);
    bool saved = false;
    if (text == NULL) {
        SDL_SetError("There is not enough memory.");
    } else if (!has_ending && SDL_GetPathInfo(full, NULL)) {
        // The system only asked about the name without .txt.
        SDL_SetError("There is already a file called %s. Choose that one to replace it.", open_file_name(full));
    } else {
        // If the disk is full, the old file is still there.
        saved = SDL_SaveFile(unfinished, text, SDL_strlen(text)) && SDL_RenamePath(unfinished, full);
    }
    free(text);
    SDL_free(unfinished);
    if (!saved) {
        SDL_free(full);
    }
    return saved ? full : NULL;
}

bool open_graph(const char *path, Graph *graph, Graph *originals, bool *ours)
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
    // Without the line end, because Windows has another one.
    *ours = SDL_strncmp(text + skip, WRITE_FIRST_LINE, SDL_strlen(WRITE_FIRST_LINE) - 1) == 0;
    ReadError error;
    const bool read = graph_read_all(graph, originals, text + skip, 0, &error);
    SDL_free(text);
    if (!read) {
        return SDL_SetError("%s, line %d: %s", name, error.line, error.message);
    }
    if (graph_output(graph) == NO_NODE) {
        return SDL_SetError("%s: there must be an Output, or a last node that makes an image, like Color.", name);
    }
    return true;
}
