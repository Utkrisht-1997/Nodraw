// SPDX-License-Identifier: GPL-3.0-or-later
#include "library.h"

#include <SDL3/SDL.h>

static const struct {
    const char *folder, *ending;
} places[LIBRARY_COUNT] = {
    [LIBRARY_PALETTES] = {"palettes", ".txt"},
    [LIBRARY_COLORS] = {"colors", ".hex"},
    [LIBRARY_MATERIALS] = {"materials", ".txt"},
};

// The names belong to this list. NULL means that it has to be read again.
static char **names[LIBRARY_COUNT];
static int version;

// The folder, or a file in it if there is a name. The caller must free it with SDL_free.
static char *find_path(Library library, const char *name)
{
    char *settings = SDL_GetPrefPath("Nodraw", "Nodraw"), *path = NULL;
    if (settings != NULL) {
        SDL_asprintf(&path, "%s%s%s%s%s", settings, places[library].folder, name != NULL ? "/" : "",
            name != NULL ? name : "", name != NULL ? places[library].ending : "");
    }
    SDL_free(settings);
    return path;
}

const char *const *library_names(Library library)
{
    if (names[library] == NULL) {
        char *folder = find_path(library, NULL), pattern[16];
        SDL_snprintf(pattern, sizeof(pattern), "*%s", places[library].ending);
        // It is one block of memory, with a NULL at the end. The order is not always that of the alphabet.
        int count = 0;
        names[library] = folder != NULL ? SDL_GlobDirectory(folder, pattern, SDL_GLOB_CASEINSENSITIVE, &count) : NULL;
        SDL_free(folder);
        for (int i = 0; i < count; i++) {
            names[library][i][SDL_strlen(names[library][i]) - SDL_strlen(places[library].ending)] = '\0';
            for (int j = i; j > 0 && SDL_strcasecmp(names[library][j - 1], names[library][j]) > 0; j--) {
                char *other = names[library][j];
                names[library][j] = names[library][j - 1];
                names[library][j - 1] = other;
            }
        }
    }
    static const char *const nothing[] = {NULL};
    return names[library] != NULL ? (const char *const *)names[library] : nothing;
}

int library_version(void)
{
    return version;
}

static void forget_names(Library library)
{
    SDL_free(names[library]);
    names[library] = NULL;
    version++;
}

char *library_load(Library library, const char *name)
{
    char *path = find_path(library, name);
    char *text = path != NULL ? SDL_LoadFile(path, NULL) : NULL;
    SDL_free(path);
    return text;
}

bool library_save(Library library, const char *name, const char *text)
{
    char file[64];
    SDL_strlcpy(file, name, sizeof(file));
    bool letters = false;
    // No system allows all of these in the name of a file.
    for (char *c = file; *c != '\0'; c++) {
        *c = SDL_strchr("/\\:*?\"<>|.", *c) != NULL || (unsigned char)*c < ' ' ? '-' : *c;
        letters = letters || (*c != ' ' && *c != '-');
    }
    char *folder = find_path(library, NULL), *path = find_path(library, file);
    const bool saved = letters && folder != NULL && path != NULL && SDL_CreateDirectory(folder)
        && SDL_SaveFile(path, text, SDL_strlen(text));
    SDL_free(folder);
    SDL_free(path);
    forget_names(library);
    return saved;
}

bool library_remove(Library library, const char *name)
{
    char *path = find_path(library, name);
    const bool removed = path != NULL && SDL_RemovePath(path);
    SDL_free(path);
    forget_names(library);
    return removed;
}
