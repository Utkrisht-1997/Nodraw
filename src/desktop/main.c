// SPDX-License-Identifier: GPL-3.0-or-later
#include "animation.h"
#include "colors.h"
#include "editor.h"
#include "examples.h"
#include "export.h"
#include "eyedropper.h"
#include "help_example.h"
#include "help_window.h"
#include "history.h"
#include "inspector.h"
#include "interface.h"
#include "menu.h"
#include "open.h"
#include "materials.h"
#include "paint.h"
#include "palette.h"
#include "panel.h"
#include "picture.h"
#include "pictures.h"
#include "points.h"
#include "previews.h"
#include "read.h"
#include "recent.h"
#include "shades.h"
#include "run.h"
#include "sheet.h"
#include "timeline.h"
#include "variation.h"
#include "variations.h"
#include "view.h"
#include "windows.h"
#include "write.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <dcimgui.h>
#include <stdlib.h>

#define START_BRIGHTNESS 92


// A program without a console has nowhere else to show a message.
static void show_error(void)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Nodraw can't start", SDL_GetError(), NULL);
}

#define MAX_LAYERS 64
#define MAX_MARKS 32
#define MAX_FRAMES 64

typedef enum {
    SHOW_OUTPUT,
    SHOW_NODE,
    SHOW_ALL,
    SHOW_SEPARATE,
    SHOW_LAYER,
} Shown;

// Reset goes back to the start graph: the first sword, or the last opened or saved file.
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Graph graph, start, start_originals;
    Editor editor;
    SDL_Texture *picture;
    int seen;  // The node that is in the picture for SHOW_NODE, or NO_NODE for the output.
    int layer; // The node that is the layer for SHOW_LAYER, and its name. After a change, it may be another node.
    char layer_name[2 * NODE_NAME_SIZE + 2];
    Panel panel; // How the picture can be stretched. Only used if it is a panel.
    int brightness;
    View view; // Where the picture is in its window.
    bool fits; // As long as this is true, the whole picture is visible.
    Shown shown;
    // One picture for each layer, but only for SHOW_SEPARATE.
    SDL_Texture *layers[MAX_LAYERS];
    char names[MAX_LAYERS][2 * NODE_NAME_SIZE + 2];
    int layer_count;
    // Where the selected Rotate node turns, or the points of a Curve are, in pixels of the picture, and for which
    // node this was found.
    Line marks[MAX_MARKS];
    int mark_count, marked;
    int frame; // The one that the settings and the picture show. It counts from 0.
    bool playing;
    bool records; // Changes belong to this frame only.
    Uint64 play_start;               // In milliseconds.
    SDL_Texture *frames[MAX_FRAMES]; // Those that were made since the last change. The others are NULL.
    bool old_frames[MAX_FRAMES]; // They stay until there is a new one, or the timeline would blink.
    bool needs_frames; // More of them may be missing or old.
    // The Paint node of the last frame, and what the picture showed before a new one took its place.
    int painted, layer_before;
    Shown shown_before;
    bool alone;
    bool grows;        // The window of the picture is about to change its size.
    bool shows_import; // The drawing that becomes a node was not chosen in the menu between the nodes.
    Previews previews;
    bool small_pictures; // Whether the nodes show them.
    Variations variations;
    SDL_Texture *before; // The picture without that turn. NULL if no Rotate node is selected.
    bool running;
    char name[128];   // Of the open file, for the title.
    char *path;       // Where Ctrl+S saves. NULL if it has to ask.
    Export export;
    char note[160];     // Says that the picture was saved, until it changes.
    char *saved_text; // What the open file would be without any changes.
    // After saving, Nodraw opens the next file, makes a new picture if that is empty, or closes if it is NULL.
    bool leaving;
    int updated; // The box that gets another drawing.
    char *next;
    History history;
    int direction; // -1 to undo in the next frame, 1 to redo, or 0.
} App;

static void free_layers(App *app)
{
    while (app->layer_count > 0) {
        app->layer_count--;
        drop_texture(app->layers[app->layer_count]);
    }
}

static void free_frames(App *app)
{
    for (int i = 0; i < MAX_FRAMES; i++) {
        drop_texture(app->frames[i]);
        app->frames[i] = NULL;
    }
}

// Two boxes can contain nodes with the same name.
static void write_layer_name(const Graph *graph, int index, char *name, size_t size)
{
    const Node *node = &graph->nodes[index];
    const char *box = node->group == NO_NODE ? "" : graph->nodes[node->group].name;
    SDL_snprintf(name, size, "%s%s%s", box, box[0] == '\0' ? "" : ": ", node->name);
}

static bool update_layers(App *app)
{
    Layer layers[MAX_LAYERS];
    const int count = graph_layers(&app->graph, layers, MAX_LAYERS);
    free_layers(app);
    for (int i = 0; i < count; i++) {
        Image image;
        if (!graph_run_layer(&app->graph, layers[i], &image)) {
            return false;
        }
        app->layers[i] = make_texture(app->renderer, &image);
        write_layer_name(&app->graph, layers[i].node, app->names[i], sizeof(app->names[i]));
        image_free(&image);
        if (app->layers[i] == NULL) {
            return false;
        }
        app->layer_count++;
    }
    return true;
}

// The node whose result is in the picture: the selected one if the user wants that, or else the output.
static int find_seen(const App *app)
{
    const int selected = app->editor.selected;
    const bool usable = app->shown == SHOW_NODE && selected != NO_NODE && selected < app->graph.count;
    return usable && app->graph.nodes[selected].kind != NODE_OUTPUT ? selected : NO_NODE;
}

// Tells whether the layer that the user wants to see still exists.
static bool has_layer(const App *app, const Graph *graph)
{
    char name[sizeof(app->layer_name)];
    if (app->shown != SHOW_LAYER || app->layer >= graph->count) {
        return false;
    }
    write_layer_name(graph, app->layer, name, sizeof(name));
    return SDL_strcmp(name, app->layer_name) == 0;
}

// Without this layer, because of a closed eye for example, the picture is empty. The caller must free the image, but
// only if this returns true.
static bool run_layer(const App *app, const Graph *graph, Image *image)
{
    Layer layers[MAX_LAYERS];
    const int count = graph_layers(graph, layers, MAX_LAYERS);
    for (int i = 0; i < count; i++) {
        if (layers[i].node == app->layer) {
            return graph_run_layer(graph, layers[i], image);
        }
    }
    return image_create(image, app->picture->w, app->picture->h);
}

// Makes what the view shows of this graph. The caller must free the image, but only if this returns true.
static bool run_shown(const App *app, Graph *graph, Image *image)
{
    const int output = graph_output(graph), seen = find_seen(app);
    int node, input;
    if (seen != NO_NODE) {
        return graph_run_node(graph, seen, image);
    }
    if (has_layer(app, graph)) {
        return run_layer(app, graph, image);
    }
    if (app->shown == SHOW_ALL || app->shown == SHOW_SEPARATE) {
        return graph_run_all(graph, image);
    }
    // If nothing reaches the output, the picture is empty but has its size.
    const double *size = graph->nodes[output].settings;
    return graph_find_empty(graph, output, &node, &input) ? image_create(image, (int)size[0], (int)size[1])
                                                          : graph_run(graph, output, image);
}

// Shows another frame, or the same one after the graph was replaced. The picture has to be updated after that.
static void go_to_frame(App *app, int frame)
{
    const Timing timing = animation_timing(&app->graph);
    app->frame = SDL_clamp(frame, 0, timing.frames - 1);
    animation_show(&app->graph, timing, app->frame);
}

// Returns false, keeping the old picture, if the graph can't make one.
static bool update_picture(App *app)
{
    Image image;
    if (!run_shown(app, &app->graph, &image)) {
        SDL_SetError("The picture can't be made.");
        return false;
    }
    SDL_Texture *texture = make_texture(app->renderer, &image);
    app->panel = panel_find(&image, (Sheet){1, 1}, 1, image.width, image.height);
    image_free(&image);
    if (texture == NULL) {
        return false;
    }
    app->fits = app->fits || app->picture == NULL || app->picture->w != texture->w
        || app->picture->h != texture->h;
    drop_texture(app->picture);
    app->picture = texture;
    SDL_memset(app->old_frames, true, sizeof(app->old_frames));
    variations_clear(&app->variations);
    app->previews.old = true;
    app->note[0] = '\0';
    app->marked = NO_NODE;
    app->seen = find_seen(app);
    return app->shown != SHOW_SEPARATE || update_layers(app);
}

// After the user has changed something. First, that may have to become a key.
static void show_change(App *app)
{
    if (!editor_record(&app->graph, app->frame, app->records)) {
        app->editor.message = "This node has no room for more keys, so the change is gone.";
    }
    // The number of frames may have changed too.
    go_to_frame(app, app->frame);
    if (!update_picture(app)) {
        app->editor.message = "The picture can't be made.";
    }
}

// Which frame is in the picture now: the one with the settings, or another one while it plays.
static int find_frame(const App *app)
{
    const Timing timing = animation_timing(&app->graph);
    if (!app->playing) {
        return app->frame;
    }
    const Uint64 passed = (Uint64)((double)(SDL_GetTicks() - app->play_start) * timing.speed / 1000);
    // After the last frame, it waits a second, or you could not see how it ends.
    const int pause = timing.repeats ? 0 : (int)SDL_ceil(timing.speed);
    return SDL_min((int)(passed % (Uint64)(timing.frames + pause)), timing.frames - 1);
}

// Makes the picture of a frame, unless it exists already.
static void make_frame(App *app, int frame)
{
    if (app->frames[frame] != NULL && !app->old_frames[frame]) {
        return;
    }
    // Too big for the stack on Windows.
    static Graph moment;
    Image image;
    moment = app->graph;
    animation_show(&moment, animation_timing(&app->graph), frame);
    if (run_shown(app, &moment, &image)) {
        drop_texture(app->frames[frame]);
        app->frames[frame] = make_texture(app->renderer, &image);
        app->old_frames[frame] = false;
        image_free(&image);
    }
}

static SDL_Texture *find_picture(App *app)
{
    if (!app->playing || animation_timing(&app->graph).frames == 1) {
        app->playing = false;
        return app->picture;
    }
    const int frame = find_frame(app);
    make_frame(app, frame);
    return app->frames[frame] != NULL ? app->frames[frame] : app->picture;
}

// Makes one of the pictures for the timeline that are still missing. All at once would make Nodraw wait.
static void make_next_frame(App *app, int count)
{
    int frame = 0;
    while (frame < count && app->frames[frame] != NULL && !app->old_frames[frame]) {
        frame++;
    }
    app->needs_frames = false;
    // A drag would change them again at once.
    if (frame < count && !ImGui_IsAnyMouseDown()) {
        make_frame(app, frame);
        app->needs_frames = app->frames[frame] != NULL && !app->old_frames[frame];
    }
}

// How many milliseconds nothing changes while it plays. Drawing more often would only cost power.
static int find_pause(const App *app)
{
    const double length = 1000 / animation_timing(&app->graph).speed;
    return (int)(length - SDL_fmod((double)(SDL_GetTicks() - app->play_start), length)) + 1;
}

// Only if something has changed, because it runs the whole graph.
static void update_marks(App *app)
{
    const int node = app->editor.selected;
    if (node == app->marked && node != NO_NODE) {
        return;
    }
    app->marked = node;
    const NodeKind kind = node == NO_NODE ? NODE_OUTPUT : app->graph.nodes[node].kind;
    const bool marked = kind == NODE_AXIS || kind == NODE_CURVE || kind == NODE_PAINT
        || node_info(kind)->inputs[1] == VALUE_AXIS;
    app->mark_count = !marked ? 0
        : graph_find_marks(&app->graph, node, app->shown == SHOW_ALL || app->shown == SHOW_SEPARATE ? NO_NODE
            : app->seen != NO_NODE ? graph_result(&app->graph, app->seen) : graph_output(&app->graph),
            app->marks, MAX_MARKS);
    drop_texture(app->before);
    app->before = NULL;
    // Too big for the stack on Windows.
    static Graph straight;
    Image image;
    bool turns = false;
    straight = app->graph;
    // Moving an axis moves what turns around it, so that needs a pale copy too.
    for (int i = 0; i < straight.count && app->mark_count > 0; i++) {
        Node *user = &straight.nodes[i];
        const bool bends = user->kind == NODE_ROTATE || user->kind == NODE_ROTATE_3D || user->kind == NODE_BEND;
        if (bends && (i == node || user->inputs[1] == node)) {
            user->settings[0] = 0;
            turns = true;
        }
    }
    if (turns && run_shown(app, &straight, &image)) {
        app->before = make_texture(app->renderer, &image);
        image_free(&image);
    }
}

static bool reset(App *app)
{
    app->brightness = START_BRIGHTNESS;
    app->shown = SHOW_OUTPUT;
    app->painted = NO_NODE;
    app->alone = false;
    app->graph = app->start;
    app->playing = false;
    app->records = true;
    app->fits = true;
    go_to_frame(app, 0);
    editor_arrange(&app->editor, &app->graph, &app->start_originals);
    return update_picture(app);
}

static bool make_first_sword(App *app)
{
    ReadError error;
    if (!graph_read(&app->start, examples[0].text, 0, &error)) {
        return SDL_SetError("The first sword can't be read. %s", error.message);
    }
    return reset(app);
}

// Returns what a file would be now. The caller must free it with free. NULL if there is not enough memory.
static char *make_text(App *app)
{
    const Graph *originals = editor_store_places(&app->editor, &app->graph);
    return graph_write(&app->graph, originals);
}

static bool is_changed(App *app)
{
    char *text = make_text(app);
    const bool same = text != NULL && app->saved_text != NULL && SDL_strcmp(text, app->saved_text) == 0;
    free(text);
    return !same;
}

// Adds a step to the history if something has changed.
static void remember(App *app)
{
    const Graph *originals = editor_store_places(&app->editor, &app->graph);
    history_add(&app->history, &app->graph, originals, app->editor.inside);
}

static void undo_or_redo(App *app)
{
    const int direction = app->direction;
    app->direction = 0;
    const ImGuiPopupFlags any = ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel;
    // A text field has its own undo. An open menu or a drag may still need a node that would be gone.
    if (direction == 0 || ImGui_GetIO()->WantTextInput || ImGui_IsPopupOpen(NULL, any) || ImGui_IsAnyMouseDown()) {
        return;
    }
    // Too big for the stack on Windows.
    static Graph originals;
    int inside;
    // The last change may be so new that it isn't in there yet.
    remember(app);
    if (history_go(&app->history, direction, &app->graph, &originals, &inside)) {
        go_to_frame(app, app->frame);
        editor_restore(&app->editor, &app->graph, &originals, inside);
        update_picture(app);
    }
}

// A * behind the name means that something isn't saved.
static void show_title(App *app)
{
    char title[256];
    SDL_snprintf(title, sizeof(title), "%s%s - Nodraw " NODRAW_VERSION, app->name, is_changed(app) ? "*" : "");
    SDL_SetWindowTitle(app->window, title);
}

// From now on, this is the open file, and it has no changes. Path can be NULL.
static void set_file(App *app, const char *name, const char *path)
{
    char *copy = path != NULL ? SDL_strdup(path) : NULL;
    SDL_strlcpy(app->name, name, sizeof(app->name));
    SDL_free(app->path);
    app->path = copy;
    free(app->saved_text);
    app->saved_text = make_text(app);
    show_title(app);
}

static bool save_file(App *app, const char *path)
{
    const Graph *originals = editor_store_places(&app->editor, &app->graph);
    char *saved = save_graph(path, &app->graph, originals);
    if (saved == NULL) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Nothing was saved", SDL_GetError(), app->window);
        return false;
    }
    app->start = app->graph;
    app->start_originals = *originals;
    set_file(app, open_file_name(saved), saved);
    recent_add(saved);
    SDL_free(saved);
    return true;
}

// The path of the open file without its ending. The caller must free it with SDL_free.
static char *picture_name(const App *app)
{
    const char *path = app->path != NULL ? app->path : "picture.txt";
    const char *ending = SDL_strrchr(open_file_name(path), '.');
    char *name = SDL_strdup(path);
    if (name != NULL && ending != NULL) {
        name[ending - path] = '\0';
    }
    return name;
}

// Tells the user if there is nothing to save yet.
static bool has_picture(App *app)
{
    int node, input;
    const bool empty = graph_find_empty(&app->graph, graph_output(&app->graph), &node, &input);
    if (empty) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "The picture is empty",
            "Nothing reaches the Output yet. The line at the bottom says what is missing.", app->window);
    }
    return !empty;
}

static void show_saved(App *app, int count)
{
    if (count < 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Not everything was saved", SDL_GetError(), app->window);
    } else if (count > 0) {
        SDL_snprintf(app->note, sizeof(app->note), count == 1 ? "Saved 1 picture" : "Saved %d pictures", count);
    }
}

static void ask_to_export(App *app)
{
    char *name = picture_name(app);
    if (name != NULL && has_picture(app)) {
        export_open(&app->export, name);
    }
    SDL_free(name);
}

static void show_export(App *app)
{
    const int output = graph_output(&app->graph);
    const ExportChoice choice = export_show(&app->export, &app->graph, output);
    if (choice == EXPORT_ASKS_FOLDER) {
        folder_ask(app->window, ANSWER_FOLDER, app->export.folder);
    } else if (choice == EXPORT_STARTS) {
        int font_size;
        const Export *export = &app->export;
        show_saved(app, save_export(app->window, &app->graph, output, export->wanted, export->folder,
            export->name, &font_size));
        if (font_size > 0) {
            SDL_snprintf(app->note, sizeof(app->note), "The font size in Godot is %d", font_size);
        }
    }
}

static void save_pictures(App *app, Answer answer, const char *folder)
{
    char *name = picture_name(app);
    const int output = graph_output(&app->graph);
    const char *file = open_file_name(name);
    show_saved(app, answer == ANSWER_VARIATIONS
        ? save_variations(app->window, &app->graph, output, folder, file, variations_first(&app->variations))
        : save_layers(app->window, &app->graph, output, folder, file));
    SDL_free(name);
}

// If something is wrong with the file, the current sword stays.
static void open_file(App *app, const char *path)
{
    // Too big for the stack on Windows.
    static Graph previous, originals;
    bool ours;
    previous = app->graph;
    app->playing = false;
    if (!open_graph(path, &app->graph, &originals, &ours) || !update_picture(app)) {
        app->graph = previous;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "This file can't be opened", SDL_GetError(), app->window);
        recent_remove(path);
        return;
    }
    app->start = app->graph;
    app->frame = 0;
    app->fits = true;
    app->start_originals = originals;
    editor_arrange(&app->editor, &app->graph, &app->start_originals);
    set_file(app, open_file_name(path), ours ? path : NULL);
    if (SDL_strncmp(path, EXAMPLE_PATH, SDL_strlen(EXAMPLE_PATH)) != 0) {
        recent_add(path);
    }
    history_clear(&app->history);
    remember(app);
}

// Nothing but an Output, and nothing in "My nodes".
static void make_new(App *app)
{
    app->start.count = app->start.color_count = app->start_originals.count = 0;
    app->start.only_offered = false;
    graph_add(&app->start, NODE_OUTPUT);
    reset(app);
    set_file(app, "New picture", NULL);
    history_clear(&app->history);
    remember(app);
}

static void ask_to_save(App *app)
{
    save_ask(app->window, ANSWER_SAVE, app->path != NULL ? app->path : "picture.txt");
}

static void leave(App *app)
{
    char *next = app->next;
    app->next = NULL;
    app->leaving = false;
    if (next == NULL) {
        app->running = false;
    } else if (next[0] == '\0') {
        make_new(app);
    } else {
        open_file(app, next);
    }
    SDL_free(next);
}

// Opens the next file, makes a new picture if that is empty, or closes Nodraw if it is NULL. Before, the user can
// save what has changed.
static void ask_and_leave(App *app, const char *next)
{
    enum { CANCEL, DISCARD, SAVE };
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, SAVE, "Save"},
        {0, DISCARD, "Don't save"},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, CANCEL, "Cancel"},
    };
    char question[256];
    SDL_snprintf(question, sizeof(question), "%s has changes that aren't saved. Save them now?", app->name);
    const SDL_MessageBoxData box = {SDL_MESSAGEBOX_WARNING, app->window, "Save the changes?", question,
        SDL_arraysize(buttons), buttons, NULL};
    SDL_free(app->next);
    app->next = next != NULL ? SDL_strdup(next) : NULL;
    int answer = DISCARD;
    // If the system can't show the question, closing must still be possible.
    if (is_changed(app) && !SDL_ShowMessageBox(&box, &answer)) {
        answer = DISCARD;
    }
    // Without a path, the answer comes later, as an event.
    app->leaving = answer == SAVE;
    if (answer == SAVE && app->path == NULL) {
        ask_to_save(app);
    } else if (answer == DISCARD || (answer == SAVE && save_file(app, app->path))) {
        leave(app);
    }
}

static void run_command(App *app, Command command)
{
    app->leaving = app->leaving && command == COMMAND_NONE;
    switch (command) {
    case COMMAND_NEW: ask_and_leave(app, ""); break;
    case COMMAND_OPEN: open_ask(app->window, ANSWER_OPEN); break;
    case COMMAND_IMPORT:
        editor_find_room(&app->editor, &app->graph);
        app->shows_import = true;
        open_ask(app->window, ANSWER_DRAWING);
        break;
    case COMMAND_SAVE:
        if (app->path != NULL) {
            save_file(app, app->path);
            break;
        }
        ask_to_save(app);
        break;
    case COMMAND_SAVE_AS: ask_to_save(app); break;
    case COMMAND_EXPORT: ask_to_export(app); break;
    case COMMAND_EXPORT_LAYERS:
        if (has_picture(app)) {
            folder_ask(app->window, ANSWER_LAYERS, app->export.folder);
        }
        break;
    case COMMAND_QUIT: ask_and_leave(app, NULL); break;
    case COMMAND_UNDO: app->direction = -1; break;
    case COMMAND_REDO: app->direction = 1; break;
    case COMMAND_RESET: reset(app); break;
    case COMMAND_HELP: help_window_open(NULL); break;
    case COMMAND_NODE_HELP: {
        const int node = app->editor.selected;
        help_window_open(node != NO_NODE ? node_info(app->graph.nodes[node].kind)->name : NULL);
        break;
    }
    case COMMAND_FIRST_STEPS: help_window_open("First steps"); break;
    case COMMAND_KEYS: help_window_open("Mouse and keys"); break;
    case COMMAND_NONE:
    case COMMAND_COUNT: break;
    }
}

// Adds another drawing as one node, with the name of its file.
static void use_drawing_file(App *app, const char *path)
{
    // Too big for the stack on Windows.
    static Graph other, originals;
    bool ours;
    if (!open_graph(path, &other, &originals, &ours)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "This file can't be opened", SDL_GetError(), app->window);
        return;
    }
    char name[NODE_NAME_SIZE];
    SDL_strlcpy(name, open_file_name(path), sizeof(name));
    for (int i = 0; name[i] != '\0'; i++) {
        const char letter = name[i];
        name[i] = letter == '.' ? '\0' : letter == '_' || letter == '-' ? ' ' : letter;
    }
    name[0] = (char)SDL_toupper((unsigned char)name[0]);
    if (editor_add_drawing(&app->editor, &app->graph, &other, name, open_file_name(path))) {
        recent_add_imported(path);
        // It can be outside of what the window shows, unless the user has chosen the place.
        app->editor.fitted = app->shows_import;
        show_change(app);
        remember(app);
    }
}

// Replaces what is inside of a box with this drawing. All means every box from the same file.
static void update_drawing(App *app, const char *path, bool all)
{
    // Too big for the stack on Windows.
    static Graph other, originals;
    const int box = app->updated;
    bool ours;
    // While the user was looking for a file, the box could have changed.
    if (box >= app->graph.count || app->graph.nodes[box].kind != NODE_GROUP) {
        return;
    }
    if (!open_graph(path, &other, &originals, &ours)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "This file can't be opened", SDL_GetError(), app->window);
        return;
    }
    if (editor_update_drawing(&app->editor, &app->graph, &other, box, open_file_name(path), all)) {
        recent_add_imported(path);
        show_change(app);
        remember(app);
    }
}

// The caller must free it with SDL_free. Returns NULL if the file is nowhere that Nodraw knows.
static char *find_drawing(const App *app, const char *name)
{
    const char *known = recent_find_imported(name);
    char *path = NULL;
    if (known != NULL) {
        return SDL_strdup(known);
    }
    // On another computer, it is often next to the drawing that uses it.
    if (app->path != NULL) {
        const int folder = (int)(open_file_name(app->path) - app->path);
        SDL_asprintf(&path, "%.*s%s", folder, app->path, name);
    }
    if (path != NULL && !SDL_GetPathInfo(path, NULL)) {
        SDL_free(path);
        path = NULL;
    }
    return path;
}

static void ask_for_update(App *app)
{
    enum { CANCEL, ONE, ALL };
    const int box = app->editor.updated, count = editor_count_drawings(&app->graph, box);
    const Node *node = &app->graph.nodes[box];
    char *path = app->editor.updates_other ? NULL : find_drawing(app, node->text);
    app->updated = box;
    app->editor.updated = NO_NODE;
    if (path == NULL) {
        open_ask(app->window, ANSWER_UPDATE);
        return;
    }
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, ONE, count > 1 ? "Only this one" : "Update"},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, CANCEL, "Cancel"},
        {0, ALL, "All from this file"},
    };
    char question[1024];
    SDL_snprintf(question, sizeof(question), "Replace what is inside of %s with this file?\n\n%s\n\n"
        "What you have changed inside is lost. Undo brings it back.", node->name, path);
    const SDL_MessageBoxData question_box = {SDL_MESSAGEBOX_INFORMATION, app->window, "Update from its file?", question,
        count > 1 ? 3 : 2, buttons, NULL};
    int answer = CANCEL;
    if (SDL_ShowMessageBox(&question_box, &answer) && answer != CANCEL) {
        update_drawing(app, path, answer == ALL);
    }
    SDL_free(path);
}

// What was dropped can take the place of this drawing, or become a part of it.
static void use_dropped_drawing(App *app, const char *path)
{
    enum { CANCEL, OPEN, IMPORT };
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, IMPORT, "Import as a node"},
        {0, OPEN, "Open it"},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, CANCEL, "Cancel"},
    };
    char question[256];
    SDL_snprintf(question, sizeof(question), "Use %s as a node in this drawing, or open it instead?",
        open_file_name(path));
    const SDL_MessageBoxData box = {SDL_MESSAGEBOX_INFORMATION, app->window, "Import or open?", question,
        SDL_arraysize(buttons), buttons, NULL};
    int answer = OPEN;
    // An empty drawing has nothing that it could become a part of.
    if (app->graph.count > 1 && !SDL_ShowMessageBox(&box, &answer)) {
        answer = OPEN;
    }
    if (answer == OPEN) {
        ask_and_leave(app, path);
    } else if (answer == IMPORT) {
        editor_find_room(&app->editor, &app->graph);
        app->shows_import = true;
        use_drawing_file(app, path);
    }
}

static bool is_png(const char *path)
{
    const char *ending = SDL_strrchr(open_file_name(path), '.');
    return ending != NULL && SDL_strcasecmp(ending, ".png") == 0;
}

// Gives the picture to the Paint node that is selected.
static void use_painting_file(App *app, const char *path)
{
    const int index = app->editor.selected;
    if (index == NO_NODE || app->graph.nodes[index].kind != NODE_PAINT) {
        app->editor.message = "Select a Paint node first, and then drop the picture again.";
        return;
    }
    const int painting = open_painting(path);
    if (painting < 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "This picture can't be opened", SDL_GetError(), app->window);
        return;
    }
    const Node before = app->graph.nodes[index];
    paint_set(&app->graph.nodes[index], painting);
    editor_changed(&app->editor, &app->graph, index, &before);
    app->editor.message = "";
    show_change(app);
    remember(app);
}

static void use_palette_file(App *app, Answer answer, const char *path)
{
    if (answer == ANSWER_SAVE_COLORS ? palette_save(&app->graph, path) : palette_open(&app->graph, path)) {
        app->editor.message = update_picture(app) ? "" : "The picture can't be made.";
        remember(app);
    } else {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "The palette can't be used", SDL_GetError(), app->window);
    }
}

// Uses the file or the folder that the user has chosen.
static void handle_answer(App *app, Answer answer, const char *path)
{
    switch (answer) {
    case ANSWER_OPEN: ask_and_leave(app, path); break;
    case ANSWER_SAVE:
        if (save_file(app, path) && app->leaving) {
            leave(app);
        }
        break;
    case ANSWER_FOLDER:
    case ANSWER_LAYERS:
    case ANSWER_VARIATIONS:
        SDL_free(app->export.folder);
        app->export.folder = SDL_strdup(path);
        if (answer != ANSWER_FOLDER) {
            save_pictures(app, answer, path);
        }
        break;
    case ANSWER_COLORS:
    case ANSWER_SAVE_COLORS: use_palette_file(app, answer, path); break;
    case ANSWER_PAINTING: use_painting_file(app, path); break;
    case ANSWER_DRAWING: use_drawing_file(app, path); break;
    case ANSWER_UPDATE: update_drawing(app, path, false); break;
    case ANSWER_COUNT: break;
    }
}

static void handle_event(App *app, const SDL_Event *event)
{
    interface_event(event);
    if (event->type == SDL_EVENT_QUIT) {
        ask_and_leave(app, NULL);
    } else if (event->type == SDL_EVENT_DROP_FILE && is_png(event->drop.data)) {
        use_painting_file(app, event->drop.data);
    } else if (event->type == SDL_EVENT_DROP_FILE) {
        use_dropped_drawing(app, event->drop.data);
    } else if (event->type == SDL_EVENT_KEY_DOWN) {
        run_command(app, menu_find_key(&event->key));
    } else if (event->type == SDL_EVENT_USER && event->user.data1 != NULL) {
        handle_answer(app, (Answer)event->user.code, event->user.data1);
        SDL_free(event->user.data1);
    }
}

// Lets the user change which colors the picture can have.
static void show_colors(App *app)
{
    const PaletteChange change = palette_show(app->window, &app->graph);
    Image image;
    if (change == PALETTE_COLLECT && run_shown(app, &app->graph, &image)) {
        colors_collect(&app->graph, &image);
        image_free(&image);
    }
    if (change != PALETTE_SAME) {
        app->editor.message = update_picture(app) ? "" : "The picture can't be made.";
    }
}

// The shades of one thing, materials, and the colors of the whole picture.
static void show_palettes(App *app)
{
    if (!ImGui_BeginTabBar("palettes", 0)) {
        return;
    }
    if (ImGui_BeginTabItem("Palettes", NULL, 0)) {
        const int index = app->editor.selected;
        const Node before = app->graph.nodes[index != NO_NODE ? index : 0];
        if (shades_show(&app->graph, index)) {
            editor_changed(&app->editor, &app->graph, index, &before);
            show_change(app);
        }
        ImGui_EndTabItem();
    }
    if (ImGui_BeginTabItem("Materials", NULL, 0)) {
        const int index = app->editor.selected;
        const Node before = app->graph.nodes[index != NO_NODE ? index : 0];
        if (materials_show(&app->graph, index)) {
            editor_changed(&app->editor, &app->graph, index, &before);
            show_change(app);
        }
        ImGui_EndTabItem();
    }
    if (ImGui_BeginTabItem("Colors", NULL, 0)) {
        show_colors(app);
        ImGui_EndTabItem();
    }
    ImGui_EndTabBar();
}

// White on black, so that it can be seen on every color.
static void draw_point(float x, float y)
{
    ImDrawList *list = ImGui_GetWindowDrawList();
    const float size = ImGui_GetFontSize() / 2;
    for (int i = 0; i < 2; i++) {
        const ImU32 color = i == 0 ? 0xFF000000u : 0xFFFFFFFFu;
        const float thick = i == 0 ? 4.0f : 2.0f, end = size + thick / 2;
        ImDrawList_AddLineEx(list, (ImVec2){x - end, y}, (ImVec2){x + end, y}, color, thick, 0);
        ImDrawList_AddLineEx(list, (ImVec2){x, y - end}, (ImVec2){x, y + end}, color, thick, 0);
    }
}

// Longer than any picture, on both sides of the first place.
static void draw_line(ImVec2 from, ImVec2 to)
{
    const float x = to.x - from.x, y = to.y - from.y, length = SDL_sqrtf(x * x + y * y);
    // Scale or Taper can make it so short that it has no direction.
    if (length < 0.001f) {
        return;
    }
    const float right = x / length * 20000.0f, down = y / length * 20000.0f;
    for (int i = 0; i < 2; i++) {
        ImDrawList_AddLineEx(ImGui_GetWindowDrawList(), (ImVec2){from.x - right, from.y - down},
            (ImVec2){from.x + right, from.y + down}, i == 0 ? 0xFF000000u : 0xFFFFFFFFu, i == 0 ? 3.0f : 1.0f, 0);
    }
}

static int find_output(const App *app)
{
    int output = NO_NODE;
    for (int i = 0; i < app->graph.count; i++) {
        output = app->graph.nodes[i].kind == NODE_OUTPUT ? i : output;
    }
    return output;
}

// How many times the picture is shown next to and below itself.
typedef struct {
    int across, down;
} Tile;

static Tile find_tile(const App *app)
{
    Tile tile = {1, 1};
    const int output = find_output(app);
    // A tileset has all of its neighbors in the picture already.
    if (output != NO_NODE && app->graph.nodes[output].inputs[0] != NO_NODE
        && app->graph.nodes[app->graph.nodes[output].inputs[0]].kind != NODE_TILESET) {
        const int kind = (int)app->graph.nodes[output].settings[2];
        tile = (Tile){kind == 1 || kind == 2 ? 3 : 1, kind == 1 || kind == 3 ? 3 : 1};
    }
    return tile;
}

// Lets the user drag the points of the selected curve.
static void show_points(App *app, Screen screen, bool clicked)
{
    const int index = app->editor.selected;
    // The marks belong to the node that was selected in the last frame.
    const bool found = !app->playing && index != NO_NODE && index == app->marked && app->mark_count > 0;
    if (!found || app->graph.nodes[index].kind != NODE_CURVE) {
        return;
    }
    const Node before = app->graph.nodes[index];
    if (points_show(&app->graph.nodes[index], app->marks[0], screen, &clicked)) {
        editor_changed(&app->editor, &app->graph, index, &before);
        show_change(app);
    }
}

// The Paint node that is selected, or NO_NODE.
static int find_canvas_node(const App *app)
{
    const int index = app->editor.selected;
    return index != NO_NODE && app->graph.nodes[index].kind == NODE_PAINT && !app->playing ? index : NO_NODE;
}

// Tells whether the output uses this node, also through others.
static bool is_connected(Graph *graph, int index)
{
    bool reached[GRAPH_MAX_NODES] = {false};
    const int output = graph_output(graph);
    reached[index] = true;
    // Every round goes at least one node further, until nothing is new.
    for (bool found = true; found;) {
        found = false;
        for (int i = 0; i < graph->count * NODE_MAX_INPUTS; i++) {
            const int user = i / NODE_MAX_INPUTS, input = graph->nodes[user].inputs[i % NODE_MAX_INPUTS];
            if (input != NO_NODE && reached[input] && !reached[user]) {
                reached[user] = found = true;
            }
        }
    }
    return output != NO_NODE && reached[output];
}

// A right click takes a color out of the picture.
static void take_color(App *app, Screen screen)
{
    const ImVec2 mouse = ImGui_GetIO()->MousePos;
    const int x = (int)SDL_floorf((mouse.x - screen.corner.x) / screen.zoom);
    const int y = (int)SDL_floorf((mouse.y - screen.corner.y) / screen.zoom);
    Image image;
    if (x < 0 || y < 0 || !run_shown(app, &app->graph, &image)) {
        return;
    }
    const Color color = x < image.width && y < image.height ? image.pixels[y * image.width + x] : (Color){0};
    if (color.a > 0) {
        paint_take(color.r * 65536 + color.g * 256 + color.b);
    }
    image_free(&image);
}

static void show_paint(App *app, Screen screen, int index)
{
    // First, or the click that picks would already paint.
    const bool picks = ImGui_IsMouseClicked(ImGuiMouseButton_Right)
        || (paint_picks() && ImGui_IsMouseReleased(ImGuiMouseButton_Left));
    if (ImGui_IsItemHovered(0) && picks) {
        take_color(app, screen);
    }
    // The marks belong to the node that was selected in the last frame.
    if (index != app->marked || app->mark_count == 0) {
        return;
    }
    const Node before = app->graph.nodes[index];
    if (paint_show(&app->graph.nodes[index], app->marks[0], screen, app->picture->w, app->picture->h)) {
        editor_changed(&app->editor, &app->graph, index, &before);
        show_change(app);
    }
}

// The wheel zooms, and holding it moves. The picture, which must be the last item, begins at this corner.
static void move_view(App *app, ImVec2 corner, float scale)
{
    const ImGuiIO *io = ImGui_GetIO();
    static bool held;
    held = ImGui_IsMouseDown(ImGuiMouseButton_Middle)
        && (held || (ImGui_IsItemHovered(0) && ImGui_IsMouseClicked(ImGuiMouseButton_Middle)));
    if (ImGui_IsItemHovered(0) && io->MouseWheel != 0 && io->KeyCtrl && find_canvas_node(app) != NO_NODE) {
        paint_resize(io->MouseWheel > 0 ? 1 : -1);
    } else if (ImGui_IsItemHovered(0) && io->MouseWheel != 0) {
        app->view = view_zoom(app->view, (io->MousePos.x - corner.x) * scale, (io->MousePos.y - corner.y) * scale,
            io->MouseWheel > 0 ? 1 : -1);
        app->fits = false;
    }
    if (held && (io->MouseDelta.x != 0 || io->MouseDelta.y != 0)) {
        app->view.left += (int)SDL_roundf(io->MouseDelta.x * scale);
        app->view.top += (int)SDL_roundf(io->MouseDelta.y * scale);
        app->fits = false;
    }
}

// The buttons for the zoom. They keep the middle of the window where it is.
static void show_zoom(App *app, float width, float height)
{
    const float scale = ImGui_GetIO()->DisplayFramebufferScale.x;
    const float size = ImGui_GetFrameHeight();
    int direction = ImGui_ButtonEx("-", (ImVec2){size, size}) ? -1 : 0;
    ImGui_SameLine();
    ImGui_Text("%.0f%%", 100 * app->view.zoom);
    // The number must not move the other buttons.
    ImGui_SameLineEx(ImGui_GetStyle()->WindowPadding.x + size + 4 * ImGui_GetFontSize(), 0);
    direction = ImGui_ButtonEx("+", (ImVec2){size, size}) ? 1 : direction;
    ImGui_SameLine();
    if (ImGui_Button("Fit")) {
        app->fits = true;
    }
    if (direction != 0) {
        app->view = view_zoom(app->view, width * scale / 2, height * scale / 2, direction);
        app->fits = false;
    }
}

static void show_picture(App *app, float height)
{
    // Whole pixels of the screen, or the picture's pixels would get different sizes.
    const float scale = ImGui_GetIO()->DisplayFramebufferScale.x;
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    const float width = ImGui_GetContentRegionAvail().x;
    SDL_Texture *picture = find_picture(app);
    // A tile is shown with others around it, so that you see how they fit.
    const Tile tile = find_tile(app);
    const int across = app->picture->w * tile.across, below = app->picture->h * tile.down;
    const int room = (int)(width * scale), room_down = (int)(height * scale);
    app->view = app->fits ? view_fit(room, room_down, across, below)
                          : view_keep_inside(app->view, room, room_down, across, below);
    const View view = app->view;
    const float zoom = (float)view.zoom / scale;
    const float right = (float)app->picture->w * zoom, down = (float)app->picture->h * zoom;
    // Of the one in the middle.
    const float left = SDL_floorf(corner.x) + view.left / scale + right * (float)(tile.across / 2);
    const float top = SDL_floorf(corner.y) + view.top / scale + down * (float)(tile.down / 2);
    // While a slider in a box moves, it explains why the object goes where it goes.
    const bool moving = ImGui_IsAnyItemActive() && !ImGui_IsWindowFocused(0);
    // Nothing of it must cover the buttons.
    ImGui_PushClipRect(corner, (ImVec2){corner.x + width, corner.y + height}, true);
    for (int i = 0; i < tile.across * tile.down; i++) {
        const float x = left + right * (float)(i % tile.across - tile.across / 2);
        const float y = top + down * (float)(i / tile.across - tile.down / 2);
        draw_picture(picture, moving ? app->before : NULL, x, y, zoom, app->brightness);
    }
    const bool curve = app->marked != NO_NODE && app->graph.nodes[app->marked].kind == NODE_CURVE;
    const int paint = find_canvas_node(app);
    for (int i = 0; i < app->mark_count && !curve && paint == NO_NODE && !app->playing; i++) {
        const Line mark = app->marks[i];
        const ImVec2 from = {left + (float)mark.from.x * zoom, top + (float)mark.from.y * zoom};
        draw_line(from, (ImVec2){left + (float)mark.to.x * zoom, top + (float)mark.to.y * zoom});
        draw_point(from.x, from.y);
    }
    // Also moves on to the space below the picture.
    const bool clicked = ImGui_InvisibleButton("picture", (ImVec2){width, height}, 0);
    move_view(app, corner, scale);
    if (paint != NO_NODE) {
        show_paint(app, (Screen){{left, top}, zoom}, paint);
        ImGui_PopClipRect();
        return;
    }
    if (curve) {
        ImGui_SetItemTooltip("Drag the points, or right-click to add and remove some");
    }
    show_points(app, (Screen){{left, top}, zoom}, clicked);
    ImGui_PopClipRect();
}

// Two next to each other, or one if they are too large for that.
static void show_layers(const App *app)
{
    const float scale = ImGui_GetIO()->DisplayFramebufferScale.x, text = ImGui_GetTextLineHeightWithSpacing();
    // Leaves room for the buttons, and scrolls if there are many layers.
    const float height = ImGui_GetContentRegionAvail().y - ImGui_GetFrameHeightWithSpacing();
    ImGui_BeginChild("Layers", (ImVec2){0, height}, 0, 0);
    const float width = ImGui_GetContentRegionAvail().x, gap = ImGui_GetFontSize() / 2;
    const float size = (float)app->picture->w / scale, down = (float)app->picture->h / scale;
    const int columns = size + gap <= width / 2 ? 2 : 1;
    const float fit = (width / (float)columns - gap) / size;
    const float zoom = fit >= 1 ? SDL_floorf(fit) : 1 / SDL_ceilf(1 / SDL_max(fit, 0.01f));
    const ImVec2 start = ImGui_GetCursorScreenPos();
    for (int i = 0; i < app->layer_count; i++) {
        const float left = SDL_floorf(start.x + (float)(i % columns) * (size * zoom + gap));
        const float top = SDL_floorf(start.y + (float)(i / columns) * (down * zoom + gap + text));
        ImGui_SetCursorScreenPos((ImVec2){left, top});
        ImGui_Text("%s", app->names[i]);
        draw_picture(app->layers[i], NULL, left, top + text, zoom / scale, app->brightness);
        ImGui_SetCursorScreenPos((ImVec2){left, top + text});
        ImGui_Dummy((ImVec2){size * zoom, down * zoom});
    }
    ImGui_EndChild();
}

static void show_as(App *app, Shown shown, int layer)
{
    app->shown = shown;
    app->layer = layer;
    write_layer_name(&app->graph, layer, app->layer_name, sizeof(app->layer_name));
    app->editor.message = update_picture(app) ? "" : "The picture can't be made.";
}

// Lets the user choose what the picture and the animation show.
// A new painting is nowhere in the finished picture, so it is shown alone until another node is selected.
static void show_new_painting(App *app)
{
    const int node = find_canvas_node(app);
    if (node == app->painted) {
        return;
    }
    app->painted = node;
    const bool alone = node != NO_NODE && !is_connected(&app->graph, node);
    if (alone && !app->alone) {
        app->shown_before = app->shown;
        app->layer_before = app->layer;
        show_as(app, SHOW_NODE, 0);
    } else if (!alone && app->alone && app->shown == SHOW_NODE) {
        show_as(app, app->shown_before, app->layer_before);
    }
    app->alone = alone;
}

static void show_view_switch(App *app)
{
    static const char *const names[] = {"Finished picture", "Only the selected node", "Everything, also unconnected",
        "All layers side by side"};
    const bool layer = has_layer(app, &app->graph);
    app->shown = app->shown == SHOW_LAYER && !layer ? SHOW_OUTPUT : app->shown;
    Layer layers[MAX_LAYERS];
    const int count = graph_layers(&app->graph, layers, MAX_LAYERS);
    bool visible = !layer;
    for (int i = 0; i < count; i++) {
        visible = visible || layers[i].node == app->layer;
    }
    char title[sizeof(app->layer_name) + 16];
    SDL_snprintf(title, sizeof(title), "%s%s", layer ? app->layer_name : names[app->shown], visible ? "" : " (hidden)");
    ImGui_SetNextItemWidth(-1);
    if (ImGui_BeginCombo("##shown", title, ImGuiComboFlags_HeightLarge)) {
        for (int i = 0; i < 4; i++) {
            if (ImGui_SelectableEx(names[i], (int)app->shown == i, 0, (ImVec2){0, 0})) {
                show_as(app, (Shown)i, 0);
            }
        }
        if (ImGui_IsKeyPressed(ImGuiKey_Escape)) {
            ImGui_CloseCurrentPopup();
        }
        ImGui_SeparatorText("One layer");
        for (int i = 0; i < count; i++) {
            const int node = layers[i].node;
            char name[sizeof(app->layer_name)];
            write_layer_name(&app->graph, node, name, sizeof(name));
            ImGui_PushIDInt(node);
            if (ImGui_SelectableEx(name, layer && node == app->layer, 0, (ImVec2){0, 0})) {
                show_as(app, SHOW_LAYER, node);
            }
            ImGui_PopID();
        }
        ImGui_EndCombo();
    }
    // Another one may be selected now.
    if (app->seen != find_seen(app)) {
        app->editor.message = update_picture(app) ? "" : "The picture can't be made.";
    }
}

// Shows a panel as wide as it fits, in the way that Godot will stretch it.
static void show_stretched(App *app)
{
    const Panel panel = app->panel;
    SDL_Texture *picture = find_picture(app);
    const float zoom = 2, width = ImGui_GetContentRegionAvail().x;
    const float least = (float)(panel.margin_top + panel.margin_bottom + 2) * zoom;
    const float height = SDL_max(ImGui_GetFrameHeight() * 2, least);
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    // Where the pieces begin and end, in the window and in the picture.
    const float x[] = {0, (float)panel.margin_left * zoom, width - (float)panel.margin_right * zoom, width};
    const float y[] = {0, (float)panel.margin_top * zoom, height - (float)panel.margin_bottom * zoom, height};
    const int u[] = {0, panel.margin_left, panel.width - panel.margin_right, panel.width};
    const int v[] = {0, panel.margin_top, panel.height - panel.margin_bottom, panel.height};
    const float across = 1 / (float)picture->w, down = 1 / (float)picture->h;
    ImDrawList *list = ImGui_GetWindowDrawList();
    const ImTextureRef texture = {._TexID = (ImTextureID)(uintptr_t)picture};
    ImDrawList_AddCallback(list, ImGui_GetPlatformIO()->DrawCallback_SetSamplerNearest);
    for (int i = 0; i < 9; i++) {
        const int a = i % 3, b = i / 3;
        ImDrawList_AddImageEx(list, texture, (ImVec2){corner.x + x[a], corner.y + y[b]},
            (ImVec2){corner.x + x[a + 1], corner.y + y[b + 1]},
            (ImVec2){(float)(panel.left + u[a]) * across, (float)(panel.top + v[b]) * down},
            (ImVec2){(float)(panel.left + u[a + 1]) * across, (float)(panel.top + v[b + 1]) * down},
            0xFFFFFFFFu);
    }
    ImDrawList_AddCallback(list, ImGui_GetPlatformIO()->DrawCallback_SetSamplerLinear);
    ImGui_Dummy((ImVec2){width, height});
}

static void show_time(App *app)
{
    static const char *const states[MAX_STATES] = {"Normal", "Mouse over it", "Pressed", "Disabled"};
    const Timing timing = animation_timing(&app->graph);
    if (ImGui_Button(app->playing ? "Stop" : "Play")) {
        app->playing = !app->playing;
        app->play_start = SDL_GetTicks();
    }
    ImGui_SameLine();
    ImGui_Checkbox("Record", &app->records);
    ImGui_SetItemTooltip("%s", timing.states ? "What you change belongs to this state only."
            : "What you change belongs to this frame only.\nNodraw makes the frames in between.");
    ImGui_SameLine();
    if (timing.states) {
        ImGui_Text("%s", states[app->frame]);
    } else {
        ImGui_Text("Frame %d of %d", app->frame + 1, timing.frames);
    }
    int frame = app->frame;
    make_next_frame(app, timing.frames);
    if (timeline_show(&app->graph, app->editor.selected, timing, app->frames, find_frame(app), &frame,
            &app->editor.message)) {
        app->playing = app->playing && frame == app->frame;
        go_to_frame(app, frame);
        app->editor.message = update_picture(app) ? "" : "The picture can't be made.";
    }
}

static void show_picture_window(App *app)
{
    if (app->shown == SHOW_SEPARATE) {
        show_layers(app);
        show_view_switch(app);
        return;
    }
    // Leaves room for what is below.
    const bool paints = find_canvas_node(app) != NO_NODE;
    if (paints && ImGui_IsKeyPressed(ImGuiKey_Escape) && !ImGui_GetIO()->WantTextInput && !app->editor.had_menu
        && app->editor.inside == NO_NODE) {
        editor_select_nothing(&app->editor);
        return;
    }
    const float line = ImGui_GetFrameHeightWithSpacing();
    const bool stretches = animation_timing(&app->graph).states;
    const float rest = (paints ? paint_colors_height(&app->graph) : 0) + (stretches ? 3 * line : 0)
        + (app->note[0] != '\0' ? 2 : 1) * line;
    const ImVec2 room = ImGui_GetContentRegionAvail();
    const float height = SDL_max(room.y - rest, line);
    if (paints) {
        if (paint_show_tools()) {
            painting_ask(app->window);
        }
        ImGui_SameLine();
        ImGui_SetCursorPosY(ImGui_GetCursorStartPos().y);
    }
    const float width = ImGui_GetContentRegionAvail().x;
    show_picture(app, height);
    if (paints) {
        ImGui_SetCursorPosX(ImGui_GetCursorStartPos().x);
        paint_show_colors(&app->graph);
    }
    if (stretches) {
        show_stretched(app);
    }
    show_zoom(app, width, height);
    ImGui_SameLine();
    show_view_switch(app);
    if (paints && (app->shown == SHOW_OUTPUT || app->alone) && !is_connected(&app->graph, app->editor.selected)) {
        app->editor.message = "This painting isn't connected to Output yet.";
    }
    ImGui_TextUnformatted(app->note);
}

static void show_variations(App *app)
{
    uint32_t seed = 0;
    const Choice choice = variations_show(&app->variations, app->renderer, &app->graph, app->brightness, &seed);
    if (choice == CHOICE_TAKE) {
        variation_apply(&app->graph, seed);
        app->editor.message = update_picture(app) ? "" : "The picture can't be made.";
        // Back to the nodes, which are behind this.
        windows_set_open(WINDOW_VARIATIONS, false);
    } else if (choice == CHOICE_SAVE) {
        folder_ask(app->window, ANSWER_VARIATIONS, app->export.folder);
    }
}

static void show_window(App *app, WindowKind window)
{
    switch (window) {
    case WINDOW_NODES:
        layout_set_pictures(app->small_pictures);
        if (app->small_pictures) {
            previews_update(&app->previews, app->renderer, &app->graph, app->editor.inside);
        }
        app->editor.pictures = app->previews.pictures;
        if (show_nodes(&app->editor, &app->graph)) {
            show_change(app);
        }
        break;
    case WINDOW_PICTURE: show_picture_window(app); break;
    case WINDOW_ANIMATION: show_time(app); break;
    case WINDOW_PALETTE: show_palettes(app); break;
    case WINDOW_VARIATIONS: show_variations(app); break;
    case WINDOW_INSPECTOR:
        if (inspector_show(&app->editor, &app->graph)) {
            show_change(app);
        }
        break;
    case WINDOW_HELP: help_window_show(app->renderer); break;
    case WINDOW_COUNT: break;
    }
}

static void draw(App *app)
{
    interface_begin();
    undo_or_redo(app);
    editor_watch(&app->graph);
    const MenuState state = {history_can_go(&app->history, -1), history_can_go(&app->history, 1)};
    const char *file = NULL;
    run_command(app, menu_show(state, &app->small_pictures, &app->brightness, &file));
    if (file != NULL) {
        ask_and_leave(app, file);
    }
    // While it plays, everything stays where it is.
    app->grows = !app->playing && windows_let_paint(find_canvas_node(app) != NO_NODE);
    windows_show_space();
    for (int i = 0; i < WINDOW_COUNT; i++) {
        // Without an animation, there is more room for the rest.
        if (i == WINDOW_ANIMATION && animation_timing(&app->graph).frames == 1) {
            continue;
        }
        const bool seen = windows_begin((WindowKind)i);
        if (seen) {
            show_window(app, (WindowKind)i);
            windows_end();
        }
        if (i == WINDOW_NODES) {
            // Nobody waits for them while this window is closed or behind another one.
            app->previews.more = app->previews.more && seen && app->small_pictures;
            show_new_painting(app);
            update_marks(app);
        }
    }
    if (app->editor.updated != NO_NODE) {
        ask_for_update(app);
    }
    if (app->editor.wants_drawing) {
        app->editor.wants_drawing = app->shows_import = false;
        open_ask(app->window, ANSWER_DRAWING);
    }
    show_export(app);
    eyedropper_show();
    // A whole drag is one step. Without the mouse, a change is remembered when it gets quiet.
    if (ImGui_IsMouseReleased(ImGuiMouseButton_Left) || ImGui_IsMouseReleased(ImGuiMouseButton_Right)) {
        remember(app);
    }

    SDL_SetRenderDrawColor(app->renderer, 26, 26, 32, 255);
    SDL_RenderClear(app->renderer);
    interface_draw(app->renderer);
    eyedropper_read(app->renderer);
    SDL_RenderPresent(app->renderer);
    free_dropped_textures();
}

// A window looks equally large on every screen, but always fits on it.
static SDL_Point window_size(void)
{
    const SDL_DisplayID display = SDL_GetPrimaryDisplay();
    const float scale = SDL_max(SDL_GetDisplayContentScale(display), 1);
    SDL_Rect screen = {0, 0, 1280, 720};
    SDL_GetDisplayUsableBounds(display, &screen);
    return (SDL_Point){(int)SDL_min(1280 * scale, screen.w * 0.9f), (int)SDL_min(720 * scale, screen.h * 0.9f)};
}

int main(int argc, char **argv)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        show_error();
        return 1;
    }

    // Too big for the stack on Windows.
    static App app = {.small_pictures = true};
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    const SDL_Point size = window_size();
    bool opened = false;
    if (SDL_CreateWindowAndRenderer("Nodraw " NODRAW_VERSION, size.x, size.y, flags, &app.window, &app.renderer)) {
        SDL_SetRenderVSync(app.renderer, 1);
        materials_start(app.renderer);
        opened = make_first_sword(&app) && interface_start(app.window, app.renderer);
    }
    if (opened) {
        set_file(&app, "New picture", NULL);
        remember(&app);
    }
    if (!opened) {
        show_error();
    } else if (argc > 1) {
        // Windows does this when a file is opened with Nodraw.
        draw(&app);
        open_file(&app, argv[1]);
    }

    // The interface handles about one key or click per frame, so fast typing needs several.
    const int frames_after_event = 20;
    int frames = frames_after_event;
    app.running = opened;
    while (app.running) {
        draw(&app);
        frames = (app.needs_frames || app.grows || app.previews.more) && frames < 3 ? 3 : frames - 1;
        if (frames == 1) {
            // Not in every frame, because it has to write the whole text.
            show_title(&app);
            if (!ImGui_IsAnyMouseDown()) {
                remember(&app);
            }
        }
        // With nothing left to draw, sleep until something happens.
        SDL_Event event;
        bool happened = frames > 0 ? SDL_PollEvent(&event)
            : app.playing                ? SDL_WaitEventTimeout(&event, find_pause(&app))
                                         : SDL_WaitEvent(&event);
        while (happened) {
            handle_event(&app, &event);
            frames = frames_after_event;
            happened = SDL_PollEvent(&event);
        }
    }

    if (opened) {
        interface_stop();
    }
    history_clear(&app.history);
    free(app.saved_text);
    SDL_free(app.path);
    SDL_free(app.export.folder);
    SDL_free(app.next);
    drop_texture(app.picture);
    drop_texture(app.before);
    free_frames(&app);
    variations_clear(&app.variations);
    previews_clear(&app.previews);
    help_example_clear();
    materials_clear();
    free_layers(&app);
    free_dropped_textures();
    SDL_DestroyRenderer(app.renderer);
    SDL_DestroyWindow(app.window);
    SDL_Quit();
    return opened ? 0 : 1;
}
