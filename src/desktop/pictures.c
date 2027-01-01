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

// The shaders of older versions, as shader_mark sees them. When the shader changes, the last one belongs here too.
static const Uint32 old_shaders[] = {0xD5A49AE9, 0x65DEEDAF, 0xB17E0E96, 0xA03754CE, 0xF3AD5837};

// Another number for every text. Git may have changed the ends of the lines.
static Uint32 shader_mark(const char *text)
{
    Uint32 mark = 2166136261u;
    for (; *text != 0; text++) {
        mark = *text == '\r' ? mark : (mark ^ (Uint8)*text) * 16777619u;
    }
    return mark;
}

// Replaces an older shader, but not one that somebody has changed.
static bool save_shader(const char *folder)
{
    char *path = NULL, *text = NULL;
    SDL_asprintf(&path, "%s/%s", folder, SHEET_SHADER);
    char *there = path != NULL ? SDL_LoadFile(path, NULL) : NULL;
    bool old = false;
    for (size_t i = 0; there != NULL && i < SDL_arraysize(old_shaders); i++) {
        old = old || shader_mark(there) == old_shaders[i];
    }
    SDL_free(there);
    size_t size = 1;
    for (size_t i = 0; i < SDL_arraysize(GODOT_SHADER); i++) {
        size += SDL_strlen(GODOT_SHADER[i]);
    }
    text = SDL_calloc(size, 1);
    for (size_t i = 0; text != NULL && i < SDL_arraysize(GODOT_SHADER); i++) {
        SDL_strlcat(text, GODOT_SHADER[i], size);
    }
    const bool saved = path != NULL && text != NULL
        && (old ? SDL_SaveFile(path, text, size - 1) : save_once(folder, SHEET_SHADER, "", text));
    SDL_free(path);
    SDL_free(text);
    return saved;
}

// Saves what Godot needs to paint with a tileset. Files that are already there stay, because collisions may have been
// added in Godot, or a whole level. They still fit, since the order of the tiles never changes.
static bool save_tileset(const Graph *graph, int result, const char *folder, const char *name)
{
    const Node *output = &graph->nodes[result];
    const int width = (int)output->settings[0], height = (int)output->settings[1];
    const size_t size = (size_t)tileset_write(name, width, height, NULL, 0) + 1;
    char *text = SDL_malloc(size), map[4096];
    const bool saved = text != NULL && tileset_write(name, width, height, text, size) > 0
        && save_once(folder, name, "_tileset.tres", text)
        && tileset_write_map(name, sheet_shades(graph), map, sizeof(map)) < (int)sizeof(map)
        && save_once(folder, name, "_map.tscn", map);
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

// Saves how Godot has to stretch a panel, or a button with all of its states.
static bool save_panel(const Graph *graph, const Image *image, Sheet sheet, const char *folder, const char *name)
{
    const int frames = animation_timing(graph).frames;
    const int width = image->width / sheet.columns, height = image->height / sheet.rows;
    const Panel panel = panel_find(image, sheet, frames, width, height);
    char text[4096], *picture = NULL, *path = NULL;
    SDL_asprintf(&picture, "%s.png", name);
    SDL_asprintf(&path, "%s/%s.tres", folder, name);
    const int size = panel_write(panel, sheet, frames, width, height, picture, text, sizeof(text));
    const bool saved = size < (int)sizeof(text) && SDL_SaveFile(path, text, (size_t)size);
    SDL_free(picture);
    SDL_free(path);
    return saved;
}

// Saves all letters in the look of this graph as a picture, and a .fnt file next to it.
static int save_font(SDL_Window *window, const Graph *graph, int result, const char *folder, const char *name,
    int *size)
{
    Image image = {0};
    Font font;
    if (!font_draw(graph, result, &image, &font)) {
        SDL_SetError("A font needs a Text node, for the look of its letters.");
        return -1;
    }
    char text[16384], *picture = NULL, *path = NULL, *letters = NULL;
    SDL_asprintf(&picture, "%s.png", name);
    SDL_asprintf(&path, "%s/%s", folder, picture);
    SDL_asprintf(&letters, "%s/%s.fnt", folder, name);
    const int length = font_write(&font, &image, picture, text, sizeof(text));
    int saved = save_all(window, &image, &path, 1);
    if (saved == 1 && (length >= (int)sizeof(text) || !SDL_SaveFile(letters, text, (size_t)length))) {
        saved = -1;
    }
    SDL_free(picture);
    SDL_free(letters);
    *size = font.line;
    return saved;
}

static int find_kind(const Graph *graph, int result)
{
    const Node *output = &graph->nodes[result];
    return output->kind == NODE_OUTPUT ? (int)output->settings[2] : 0;
}

static bool is_tileset(const Graph *graph, int result)
{
    const int source = graph->nodes[result].inputs[0];
    return graph->nodes[result].kind == NODE_OUTPUT && source != NO_NODE
        && graph->nodes[source].kind == NODE_TILESET;
}

ExportInfo export_part(const Graph *graph, int result, ExportPart part)
{
    static const ExportInfo infos[EXPORT_COUNT] = {
        {"Shaded picture", ".png", "The picture as you see it, with the light of Nodraw. For a game without lights"},
        {"Plain colors", "_color.png", "The colors without any light. The game adds its own"},
        {"Normal map", "_normal.png", "Tells the light of a game which way each pixel looks"},
        {"Height map", "_height.png", "Tells a game how far each pixel sticks out, for shadows"},
        {"Shine map", "_specular.png", "Tells a game how strongly each pixel glints"},
        {"All shades", "_shades.png", "All shades of every pixel, so that a game has the same colors as here"},
        {"Scene for Godot", "_scene.tscn", "Everything put together for Godot 4. Drag it into your own scene"},
    };
    const int kind = find_kind(graph, result);
    if (kind == KIND_FONT) {
        return part != EXPORT_SHADED ? (ExportInfo){0}
            : (ExportInfo){"Font for Godot", ".fnt", "A picture of all letters, and a file that says where each is"};
    }
    if (part != EXPORT_GODOT) {
        // A button has no light.
        return kind == KIND_PANEL && part != EXPORT_SHADED ? (ExportInfo){0} : infos[part];
    }
    return kind == KIND_PANEL ? (ExportInfo){"Style for Godot", ".tres", "Tells Godot how to stretch it to any size"}
        : is_tileset(graph, result)
        ? (ExportInfo){"Tileset for Godot", "_tileset.tres", "The tileset, and a map that you can paint on in Godot"}
        : animation_timing(graph).frames > 1
        ? (ExportInfo){infos[part].name, "_animation.tscn", infos[part].purpose} : infos[part];
}

// Saves what puts the pictures together. Somebody may have changed the shaders and the script, so older ones stay.
static bool save_for_godot(const Graph *graph, int result, const Image *shaded, Sheet sheet, const char *folder,
    const char *name)
{
    if (find_kind(graph, result) == KIND_PANEL) {
        return save_panel(graph, shaded, sheet, folder, name);
    }
    const bool tiles = is_tileset(graph, result);
    return save_shader(folder)
        && (tiles || (save_once(folder, SHEET_SHADOW, "", GODOT_SHADOW)
                && save_once(folder, SHEET_SCRIPT, "", GODOT_SCRIPT)))
        && (tiles ? save_tileset(graph, result, folder, name)
                  : save_scene(graph, sheet, folder, name));
}

int save_export(SDL_Window *window, const Graph *graph, int result, const bool wanted[EXPORT_COUNT],
    const char *folder, const char *name, int *font_size)
{
    static const Drawing drawings[EXPORT_SHADES] = {DRAW_FINISHED, DRAW_COLORS, DRAW_NORMALS, DRAW_HEIGHTS,
        DRAW_GLINTS};
    *font_size = 0;
    if (find_kind(graph, result) == KIND_FONT) {
        return save_font(window, graph, result, folder, name, font_size);
    }
    Image images[EXPORT_GODOT] = {0}, shaded = {0};
    char *paths[EXPORT_GODOT] = {0};
    Sheet sheet = {1, 1, 0}, any;
    const bool godot = wanted[EXPORT_GODOT];
    bool made = !godot || sheet_draw(graph, result, DRAW_FINISHED, &shaded, &sheet);
    for (int i = 0; made && i < EXPORT_GODOT; i++) {
        const ExportInfo info = export_part(graph, result, (ExportPart)i);
        // What is for Godot needs its pictures: the shaded one for a panel, and the others for a scene.
        const bool needed = godot && (find_kind(graph, result) == KIND_PANEL || i != EXPORT_SHADED);
        if (info.name != NULL && (wanted[i] || needed)) {
            made = i == EXPORT_SHADES ? sheet_draw_shades(graph, result, &images[i])
                : sheet_draw(graph, result, drawings[i], &images[i], &any);
            SDL_asprintf(&paths[i], "%s/%s%s", folder, name, info.ending);
        }
    }
    if (!made) {
        for (int i = 0; i < EXPORT_GODOT; i++) {
            image_free(&images[i]);
            SDL_free(paths[i]);
        }
        image_free(&shaded);
        return fail();
    }
    int saved = save_all(window, images, paths, EXPORT_GODOT);
    if (saved > 0 && godot && !save_for_godot(graph, result, &shaded, sheet, folder, name)) {
        saved = -1;
    }
    image_free(&shaded);
    return saved;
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
