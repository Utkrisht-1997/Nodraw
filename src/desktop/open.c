// SPDX-License-Identifier: GPL-3.0-or-later
#include "open.h"

#include "painting.h"
#include "examples.h"
#include "read.h"
#include "write.h"

#include <stdlib.h>

// Far more than 256 nodes need. It stops us from loading a film by mistake.
// A large painting with many colors needs several MB.
#define MAX_FILE_SIZE 20000000

static const SDL_DialogFileFilter filters[] = {{"Text files", "txt"}, {"All files", "*"}};
static const SDL_DialogFileFilter picture_filters[] = {{"PNG pictures", "png"}};
static const SDL_DialogFileFilter color_filters[] = {{"Palettes", "hex"}, {"All files", "*"}};
static Answer answers[ANSWER_COUNT] = {ANSWER_OPEN, ANSWER_SAVE, ANSWER_LAYERS, ANSWER_FOLDER,
    ANSWER_VARIATIONS, ANSWER_COLORS, ANSWER_SAVE_COLORS, ANSWER_PAINTING, ANSWER_DRAWING, ANSWER_UPDATE};

// This can run on another thread, so it only passes the answer on. Data is one of the answers.
static void SDLCALL send_answer(void *data, const char *const *paths, int filter)
{
    (void)filter;
    if (paths != NULL && paths[0] != NULL) {
        SDL_Event event = {.type = SDL_EVENT_USER};
        event.user.code = *(const Answer *)data;
        event.user.data1 = SDL_strdup(paths[0]);
        SDL_PushEvent(&event);
    }
}

void open_ask(SDL_Window *window, Answer answer)
{
    SDL_ShowOpenFileDialog(send_answer, &answers[answer], window, filters, SDL_arraysize(filters), NULL, false);
}

void save_ask(SDL_Window *window, Answer answer, const char *name)
{
    SDL_ShowSaveFileDialog(send_answer, &answers[answer], window, filters, SDL_arraysize(filters), name);
}

void colors_ask(SDL_Window *window, Answer answer)
{
    const int count = SDL_arraysize(color_filters);
    if (answer == ANSWER_SAVE_COLORS) {
        SDL_ShowSaveFileDialog(send_answer, &answers[answer], window, color_filters, count, "palette.hex");
    } else {
        SDL_ShowOpenFileDialog(send_answer, &answers[answer], window, color_filters, count, NULL, false);
    }
}

void painting_ask(SDL_Window *window)
{
    const int count = SDL_arraysize(picture_filters);
    SDL_ShowOpenFileDialog(send_answer, &answers[ANSWER_PAINTING], window, picture_filters, count, NULL, false);
}

void folder_ask(SDL_Window *window, Answer answer, const char *folder)
{
    SDL_ShowOpenFolderDialog(send_answer, &answers[answer], window, folder, false);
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

// Saves the text, or else the picture. Ending is what the path still needs, or "".
static char *save(const char *path, const char *ending, const char *text, SDL_Surface *picture)
{
    char *full = NULL, *unfinished = NULL;
    SDL_asprintf(&full, "%s%s", path, ending);
    SDL_asprintf(&unfinished, "%s.unfinished", path);
    bool saved = false;
    if (ending[0] != '\0' && SDL_GetPathInfo(full, NULL)) {
        // The system only asked about the name without the ending.
        SDL_SetError("There is already a file called %s. Choose that one to replace it.", open_file_name(full));
    } else {
        // If the disk is full, the old file is still there.
        saved = (text != NULL ? SDL_SaveFile(unfinished, text, SDL_strlen(text)) : SDL_SavePNG(picture, unfinished))
            && SDL_RenamePath(unfinished, full);
    }
    SDL_free(unfinished);
    if (!saved) {
        SDL_free(full);
    }
    return saved ? full : NULL;
}

char *save_graph(const char *path, const Graph *graph, const Graph *originals)
{
    char *text = graph_write(graph, originals);
    if (text == NULL) {
        SDL_SetError("There is not enough memory.");
        return NULL;
    }
    char *saved = save(path, SDL_strchr(open_file_name(path), '.') != NULL ? "" : ".txt", text, NULL);
    free(text);
    return saved;
}

char *save_picture(const char *path, const Image *image)
{
    // Not our own writer, because on Windows it can't use every letter in a path.
    SDL_Surface *surface = SDL_CreateSurfaceFrom(image->width, image->height, SDL_PIXELFORMAT_RGBA32, image->pixels,
        image->width * (int)sizeof(Color));
    if (surface == NULL) {
        return NULL;
    }
    const char *ending = SDL_strrchr(open_file_name(path), '.');
    char *saved = save(path, ending != NULL && SDL_strcasecmp(ending, ".png") == 0 ? "" : ".png", NULL, surface);
    SDL_DestroySurface(surface);
    return saved;
}

bool open_graph(const char *path, Graph *graph, Graph *originals, bool *ours)
{
    const char *name = open_file_name(path);
    SDL_PathInfo info;
    const bool usable = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE && info.size <= MAX_FILE_SIZE;
    char *text = usable ? SDL_LoadFile(path, NULL) : NULL;
    const size_t length = SDL_strlen(EXAMPLE_PATH);
    for (int i = 0; text == NULL && examples[i].name != NULL && SDL_strncmp(path, EXAMPLE_PATH, length) == 0; i++) {
        text = SDL_strcmp(examples[i].name, path + length) == 0 ? SDL_strdup(examples[i].text) : NULL;
    }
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

int open_painting(const char *path)
{
    const char *name = open_file_name(path);
    SDL_Surface *loaded = SDL_LoadPNG(path);
    // In memory, this has red first, just like Color.
    SDL_Surface *surface = loaded != NULL ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32) : NULL;
    SDL_DestroySurface(loaded);
    if (surface == NULL) {
        SDL_SetError("%s is not a PNG picture, or it is broken.", name);
        return -1;
    }
    const int width = surface->w, height = surface->h;
    int number = -1;
    Color *pixels = width <= PAINTING_MAX_SIZE && height <= PAINTING_MAX_SIZE
        ? SDL_malloc((size_t)width * (size_t)height * sizeof(Color)) : NULL;
    if (pixels != NULL) {
        // A row of the surface can be longer than its pixels.
        for (int y = 0; y < height; y++) {
            const Uint8 *row = (const Uint8 *)surface->pixels + y * surface->pitch;
            SDL_memcpy(pixels + y * width, row, (size_t)width * sizeof(Color));
        }
        number = painting_add(-width / 2, -height / 2, width, height, pixels);
    }
    if (number < 0) {
        SDL_SetError("%s has %d x %d pixels. A painting can have up to %d x %d.", name, width, height,
            PAINTING_MAX_SIZE, PAINTING_MAX_SIZE);
    }
    SDL_free(pixels);
    SDL_DestroySurface(surface);
    return number;
}
