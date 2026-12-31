// SPDX-License-Identifier: GPL-3.0-or-later
#include "pictures.h"

#include "open.h"
#include "run.h"

#define MAX_LAYERS 64

// Letters outside of ASCII stay. Everything else could mean something in a path.
static void make_plain(char *name)
{
    for (; *name != '\0'; name++) {
        const bool usable = SDL_isalnum((unsigned char)*name) || (unsigned char)*name >= 0x80;
        *name = usable ? (char)SDL_tolower((unsigned char)*name) : '_';
    }
}

// The caller must free it with SDL_free. Layer is NULL for what belongs to no layer.
static char *make_path(const Graph *graph, const Layer *layer, int number, const char *folder, const char *name)
{
    char part[2 * NODE_NAME_SIZE + 2] = "extras";
    if (layer != NULL) {
        // Two boxes can contain nodes with the same name.
        const Node *node = &graph->nodes[layer->node];
        const char *box = node->group == NO_NODE ? "" : graph->nodes[node->group].name;
        SDL_snprintf(part, sizeof(part), "%s%s%s", box, box[0] == '\0' ? "" : "_", node->name);
    }
    make_plain(part);
    char *path = NULL;
    SDL_asprintf(&path, "%s/%s_%d_%s.png", folder, name, number, part);
    return path;
}

static bool has_pixels(const Image *image)
{
    for (int i = 0; i < image->width * image->height; i++) {
        if (image->pixels[i].a > 0) {
            return true;
        }
    }
    return false;
}

static bool ask_to_replace(SDL_Window *window, int count)
{
    const SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Replace"},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"}};
    char question[128];
    SDL_snprintf(question, sizeof(question), "%d of these pictures are already in this folder. Replace them?", count);
    const SDL_MessageBoxData box = {SDL_MESSAGEBOX_WARNING, window, "Replace the pictures?", question,
        SDL_arraysize(buttons), buttons, NULL};
    int answer = 0;
    return SDL_ShowMessageBox(&box, &answer) && answer == 1;
}

int save_layers(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name)
{
    Layer layers[MAX_LAYERS];
    Image images[MAX_LAYERS + 1];
    char *paths[MAX_LAYERS + 1] = {0};
    const int count = graph_stack(graph, result, layers, MAX_LAYERS);
    int saved = 0, existing = 0, wanted = 0;
    if (!graph_run_stack(graph, result, layers, count, images)) {
        SDL_SetError("The pictures can't be made.");
        saved = -1;
    }
    for (int i = 0; i <= count && saved == 0; i++) {
        // Without an outline or a shadow, there are no extras.
        if (i < count || has_pixels(&images[i])) {
            paths[i] = make_path(graph, i < count ? &layers[i] : NULL, i + 1, folder, name);
            wanted++;
            existing += SDL_GetPathInfo(paths[i], NULL);
        }
    }
    if (saved == 0 && wanted == 0) {
        SDL_SetError("There is nothing to see. Maybe an eye is closed.");
        saved = -1;
    }
    if (saved == 0 && (existing == 0 || ask_to_replace(window, existing))) {
        for (int i = 0; i <= count && saved >= 0; i++) {
            char *path = paths[i] != NULL ? save_picture(paths[i], &images[i]) : NULL;
            saved = paths[i] == NULL ? saved : path != NULL ? saved + 1 : -1;
            SDL_free(path);
        }
    }
    for (int i = 0; i <= count; i++) {
        image_free(&images[i]);
        SDL_free(paths[i]);
    }
    return saved;
}
