// SPDX-License-Identifier: GPL-3.0-or-later
#include "recent.h"

#include <SDL3/SDL.h>

#define MAX_FILES 8

// They belong to this list. NULL comes after the last one.
static char *paths[MAX_FILES + 1];

// The caller must free it with SDL_free.
static char *find_file(void)
{
    char *folder = SDL_GetPrefPath("Nodraw", "Nodraw"), *path = NULL;
    if (folder != NULL) {
        SDL_asprintf(&path, "%srecent.txt", folder);
    }
    SDL_free(folder);
    return path;
}

// Reads the list the first time. The file has one path in each line.
static void load(void)
{
    static bool loaded;
    if (loaded) {
        return;
    }
    loaded = true;
    char *file = find_file(), *text = file != NULL ? SDL_LoadFile(file, NULL) : NULL, *rest = NULL;
    char *line = text != NULL ? SDL_strtok_r(text, "\n", &rest) : NULL;
    for (int i = 0; line != NULL && i < MAX_FILES; i++) {
        paths[i] = SDL_strdup(line);
        line = SDL_strtok_r(NULL, "\n", &rest);
    }
    SDL_free(text);
    SDL_free(file);
}

static void save(void)
{
    char *file = find_file();
    SDL_IOStream *stream = file != NULL ? SDL_IOFromFile(file, "wb") : NULL;
    for (int i = 0; stream != NULL && paths[i] != NULL; i++) {
        SDL_IOprintf(stream, "%s\n", paths[i]);
    }
    SDL_CloseIO(stream);
    SDL_free(file);
}

static void take_out(const char *path)
{
    int kept = 0;
    for (int i = 0; paths[i] != NULL; i++) {
        char *one = paths[i];
        paths[i] = NULL;
        if (SDL_strcmp(one, path) != 0) {
            paths[kept++] = one;
        } else {
            SDL_free(one);
        }
    }
}

void recent_add(const char *path)
{
    load();
    // Copied first, because it can come from this list.
    char *copy = SDL_strdup(path);
    if (copy == NULL) {
        return;
    }
    take_out(copy);
    SDL_free(paths[MAX_FILES - 1]);
    SDL_memmove(paths + 1, paths, (MAX_FILES - 1) * sizeof(paths[0]));
    paths[0] = copy;
    save();
}

void recent_remove(const char *path)
{
    load();
    take_out(path);
    save();
}

const char *recent_get(int place)
{
    load();
    return paths[place];
}

void recent_clear(void)
{
    for (int i = 0; i < MAX_FILES; i++) {
        SDL_free(paths[i]);
        paths[i] = NULL;
    }
    save();
}
