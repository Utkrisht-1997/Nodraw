// SPDX-License-Identifier: GPL-3.0-or-later
#include "pictures.h"

#include "animation.h"
#include "font.h"
#include "godot.h"
#include "open.h"
#include "panel.h"
#include "run.h"
#include "tileset.h"
#include "variation.h"
#include "variations.h"

#define MAX_LAYERS 64
#define LIGHT_PICTURES 4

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

// Saves those that have a path, and frees all images and paths. Returns the same as save_layers.
static int save_all(SDL_Window *window, Image *images, char **paths, int count)
{
    int saved = 0, existing = 0, wanted = 0;
    for (int i = 0; i < count; i++) {
        wanted += paths[i] != NULL;
        existing += paths[i] != NULL && SDL_GetPathInfo(paths[i], NULL);
    }
    if (wanted == 0) {
        SDL_SetError("There is nothing to see. Maybe an eye is closed.");
        saved = -1;
    }
    const bool allowed = wanted > 0 && (existing == 0 || ask_to_replace(window, existing));
    for (int i = 0; i < count; i++) {
        if (allowed && saved >= 0 && paths[i] != NULL) {
            char *path = save_picture(paths[i], &images[i]);
            saved = path != NULL ? saved + 1 : -1;
            SDL_free(path);
        }
        image_free(&images[i]);
        SDL_free(paths[i]);
    }
    return saved;
}

static int fail(void)
{
    SDL_SetError("The pictures can't be made.");
    return -1;
}

int save_layers(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name)
{
    Layer layers[MAX_LAYERS];
    Image images[MAX_LAYERS + 1];
    char *paths[MAX_LAYERS + 1] = {0};
    const int count = graph_stack(graph, result, layers, MAX_LAYERS);
    const bool made = graph_run_stack(graph, result, layers, count, images);
    for (int i = 0; i <= count && made; i++) {
        // Without an outline or a shadow, there are no extras.
        if (i < count || has_pixels(&images[i])) {
            paths[i] = make_path(graph, i < count ? &layers[i] : NULL, i + 1, folder, name);
        }
    }
    const int saved = save_all(window, images, paths, count + 1);
    return made ? saved : fail();
}

// Saves a text in this folder, unless there is such a file already.
static bool save_once(const char *folder, const char *name, const char *ending, const char *text)
{
    char *path = NULL;
    SDL_asprintf(&path, "%s/%s%s", folder, name, ending);
    const bool saved = path != NULL && (SDL_GetPathInfo(path, NULL) || SDL_SaveFile(path, text, SDL_strlen(text)));
    SDL_free(path);
    return saved;
}

// Saves what Godot needs to paint with a tileset. Files that are already there stay, because collisions may have been
// added in Godot, or a whole level. They still fit, since the order of the tiles never changes.
static bool save_tileset(const Node *output, const char *folder, const char *name)
{
    const int width = (int)output->settings[0], height = (int)output->settings[1];
    const size_t size = (size_t)tileset_write(name, width, height, NULL, 0) + 1;
    char *text = SDL_malloc(size), map[4096];
    const bool saved = text != NULL && tileset_write(name, width, height, text, size) > 0
        && save_once(folder, name, "_tileset.tres", text)
        && tileset_write_map(name, map, sizeof(map)) < (int)sizeof(map) && save_once(folder, name, "_map.tscn", map);
    SDL_free(text);
    return saved;
}

// Saves a scene for Godot with the picture or the animation. The user has already agreed to replace the pictures, and
// the scene must fit to them, so it is replaced too.
static bool save_scene(const Graph *graph, Sheet sheet, const char *folder, const char *name)
{
    const size_t size = (size_t)sheet_write(graph, sheet, name, NULL, 0) + 1;
    char *path = NULL, *text = SDL_malloc(size);
    SDL_asprintf(&path, "%s/%s_%s.tscn", folder, name,
        animation_timing(graph).frames > 1 ? "animation" : "scene");
    const bool saved = path != NULL && text != NULL && sheet_write(graph, sheet, name, text, size) > 0
        && SDL_SaveFile(path, text, size - 1);
    SDL_free(path);
    SDL_free(text);
    return saved;
}

// Saves a file with the name of the picture, but with another ending.
static bool save_next_to(const char *picture_path, const char *ending, const char *text, int size)
{
    const char *end = SDL_strrchr(open_file_name(picture_path), '.');
    const int length = (int)(end == NULL ? SDL_strlen(picture_path) : (size_t)(end - picture_path));
    char *path = NULL;
    SDL_asprintf(&path, "%.*s%s", length, picture_path, ending);
    const bool saved = path != NULL && SDL_SaveFile(path, text, (size_t)size);
    SDL_free(path);
    return saved;
}

bool save_panel(const Graph *graph, const Image *image, Sheet sheet, const char *picture_path)
{
    const Timing timing = animation_timing(graph);
    if (!timing.states) {
        return true;
    }
    const int width = image->width / sheet.columns, height = image->height / sheet.rows;
    const Panel panel = panel_find(image, sheet, timing.frames, width, height);
    const char *picture = open_file_name(picture_path);
    char text[4096];
    const int size = panel_write(panel, sheet, timing.frames, width, height, picture, text, sizeof(text));
    return size < (int)sizeof(text) && save_next_to(picture_path, ".tres", text, size);
}

char *save_font(const Graph *graph, int result, const char *path, int *size)
{
    Image image = {0};
    Font font;
    if (!font_draw(graph, result, &image, &font)) {
        SDL_SetError("A font needs a Text node, for the look of its letters.");
        return NULL;
    }
    char *saved = save_picture(path, &image), text[16384];
    if (saved != NULL) {
        const int length = font_write(&font, &image, open_file_name(saved), text, sizeof(text));
        if (length >= (int)sizeof(text) || !save_next_to(saved, ".fnt", text, length)) {
            SDL_free(saved);
            saved = NULL;
        }
    }
    image_free(&image);
    *size = font.line;
    return saved;
}

int save_light(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name)
{
    static const char *const names[LIGHT_PICTURES] = {"color", "normal", "height", "specular"};
    static const Drawing drawings[LIGHT_PICTURES] = {DRAW_COLORS, DRAW_NORMALS, DRAW_HEIGHTS,
        DRAW_GLINTS};
    Image images[LIGHT_PICTURES] = {0};
    char *paths[LIGHT_PICTURES] = {0};
    bool made = true;
    Sheet sheet = {1, 1};
    for (int i = 0; made && i < LIGHT_PICTURES; i++) {
        made = sheet_draw(graph, result, drawings[i], &images[i], &sheet);
    }
    for (int i = 0; made && i < LIGHT_PICTURES; i++) {
        if (has_pixels(&images[i])) {
            SDL_asprintf(&paths[i], "%s/%s_%s.png", folder, name, names[i]);
        }
    }
    int saved = save_all(window, images, paths, LIGHT_PICTURES);
    const Node *output = &graph->nodes[result];
    const int source = output->kind == NODE_OUTPUT ? output->inputs[0] : NO_NODE;
    const bool tiles = source != NO_NODE && graph->nodes[source].kind == NODE_TILESET;
    // A button has no light. Somebody may have changed the shader, so an older one stays.
    if (!made || saved != LIGHT_PICTURES || animation_timing(graph).states) {
        return made ? saved : fail();
    }
    const bool complete = save_once(folder, SHEET_SHADER, "", GODOT_SHADER)
        && (tiles || (save_once(folder, SHEET_SHADOW, "", GODOT_SHADOW)
                && save_once(folder, SHEET_SCRIPT, "", GODOT_SCRIPT)))
        && (tiles ? save_tileset(output, folder, name) : save_scene(graph, sheet, folder, name));
    return complete ? saved : -1;
}

int save_variations(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name,
    uint32_t first)
{
    // Too big for the stack on Windows.
    static Graph other;
    Image images[VARIATION_COUNT] = {0};
    char *paths[VARIATION_COUNT] = {0};
    Sheet sheet;
    bool made = true;
    for (int i = 0; made && i < VARIATION_COUNT; i++) {
        other = *graph;
        variation_apply(&other, first + (uint32_t)i);
        made = sheet_draw(&other, result, DRAW_FINISHED, &images[i], &sheet);
        SDL_asprintf(&paths[i], "%s/%s_%d.png", folder, name, (int)first + i);
    }
    if (!made) {
        for (int i = 0; i < VARIATION_COUNT; i++) {
            image_free(&images[i]);
            SDL_free(paths[i]);
        }
        return fail();
    }
    return save_all(window, images, paths, VARIATION_COUNT);
}
