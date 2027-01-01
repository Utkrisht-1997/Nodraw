// SPDX-License-Identifier: GPL-3.0-or-later
#include "recent.h"

#include "open.h"

#define MAX_FILES 8
#define MAX_IMPORTED 200

// The paths belong to their list. NULL comes after the last one.
typedef struct {
    const char *file;
    int most;
    bool loaded;
    char *paths[MAX_IMPORTED + 1];
} List;

static List opened = {.file = "recent.txt", .most = MAX_FILES};
static List imported = {.file = "imported.txt", .most = MAX_IMPORTED};

// The caller must free it with SDL_free.
static char *find_file(const List *list)
{
    char *folder = SDL_GetPrefPath("Nodraw", "Nodraw"), *path = NULL;
    if (folder != NULL) {
        SDL_asprintf(&path, "%s%s", folder, list->file);
    }
    SDL_free(folder);
    return path;
}

// Reads the list the first time. The file has one path in each line.
static void load(List *list)
{
    if (list->loaded) {
        return;
    }
    list->loaded = true;
    char *file = find_file(list), *text = file != NULL ? SDL_LoadFile(file, NULL) : NULL, *rest = NULL;
    char *line = text != NULL ? SDL_strtok_r(text, "\n", &rest) : NULL;
    for (int i = 0; line != NULL && i < list->most; i++) {
        list->paths[i] = SDL_strdup(line);
        line = SDL_strtok_r(NULL, "\n", &rest);
    }
    SDL_free(text);
    SDL_free(file);
}

static void save(const List *list)
{
    char *file = find_file(list);
    SDL_IOStream *stream = file != NULL ? SDL_IOFromFile(file, "wb") : NULL;
    for (int i = 0; stream != NULL && list->paths[i] != NULL; i++) {
        SDL_IOprintf(stream, "%s\n", list->paths[i]);
    }
    SDL_CloseIO(stream);
    SDL_free(file);
}

static void take_out(List *list, const char *path)
{
    char **paths = list->paths;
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

static void add(List *list, const char *path)
{
    load(list);
    // Copied first, because it can come from this list.
    char *copy = SDL_strdup(path);
    if (copy == NULL) {
        return;
    }
    take_out(list, copy);
    char **paths = list->paths;
    SDL_free(paths[list->most - 1]);
    SDL_memmove(paths + 1, paths, (size_t)(list->most - 1) * sizeof(paths[0]));
    paths[0] = copy;
    save(list);
}

void recent_add(const char *path)
{
    add(&opened, path);
}

void recent_remove(const char *path)
{
    load(&opened);
    take_out(&opened, path);
    save(&opened);
}

const char *recent_get(int place)
{
    load(&opened);
    return opened.paths[place];
}

void recent_clear(void)
{
    for (int i = 0; i < MAX_FILES; i++) {
        SDL_free(opened.paths[i]);
        opened.paths[i] = NULL;
    }
    save(&opened);
}

void recent_add_imported(const char *path)
{
    add(&imported, path);
}

const char *recent_find_imported(const char *name)
{
    load(&imported);
    for (int i = 0; imported.paths[i] != NULL; i++) {
        const char *path = imported.paths[i];
        if (SDL_strcmp(open_file_name(path), name) == 0 && SDL_GetPathInfo(path, NULL)) {
            return path;
        }
    }
    return NULL;
}
