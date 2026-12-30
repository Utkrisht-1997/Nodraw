// SPDX-License-Identifier: GPL-3.0-or-later
#include "editor.h"
#include "eyedropper.h"
#include "interface.h"
#include "open.h"
#include "read.h"
#include "run.h"
#include "view.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <dcimgui.h>

#define START_BRIGHTNESS 92

// What a new window shows.
static const char *const start_sword =
    "blade  = Blade\n"
    "guard  = Guard\n"
    "handle = Handle\n"
    "pommel = Pommel\n"
    "sword  = Assemble blade guard handle pommel\n"
    "turned = Rotate sword\n"
    "shaded = Shade turned\n"
    "colors = Palette\n"
    "image  = Color shaded colors\n"
    "lined  = Outline image\n"
    "result = Output lined\n";

// A program without a console has nowhere else to show a message.
static void show_error(void)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Nodraw can't start", SDL_GetError(), NULL);
}

// The caller must free the texture with SDL_DestroyTexture. NULL means failure.
static SDL_Texture *make_texture(SDL_Renderer *renderer, const Image *image)
{
    SDL_Texture *texture = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, image->width, image->height);
    if (texture != NULL) {
        SDL_UpdateTexture(texture, NULL, image->pixels, image->width * (int)sizeof(Color));
    }
    return texture;
}

// Reset goes back to the start graph: the first sword, or the last opened file.
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Graph graph, start;
    Editor editor;
    SDL_Texture *picture;
    int brightness;
    bool all_layers; // Otherwise the picture shows only what reaches Output.
} App;

// Returns false, keeping the old picture, if the graph can't make one.
static bool update_picture(App *app)
{
    Image image;
    const int output = graph_output(&app->graph);
    int node, input;
    // If nothing reaches the output, the picture is empty but keeps its size.
    const int size = app->picture != NULL ? app->picture->w : 32;
    const bool empty = graph_find_empty(&app->graph, output, &node, &input);
    const bool made = app->all_layers ? graph_run_all(&app->graph, &image)
        : empty                       ? image_create(&image, size, size)
                                      : graph_run(&app->graph, output, &image);
    if (!made) {
        SDL_SetError("The picture can't be made.");
        return false;
    }
    SDL_Texture *texture = make_texture(app->renderer, &image);
    image_free(&image);
    if (texture == NULL) {
        return false;
    }
    SDL_DestroyTexture(app->picture);
    app->picture = texture;
    return true;
}

static bool reset(App *app)
{
    app->brightness = START_BRIGHTNESS;
    app->all_layers = false;
    app->graph = app->start;
    editor_arrange(&app->editor, &app->graph);
    return update_picture(app);
}

static bool make_first_sword(App *app)
{
    ReadError error;
    if (!graph_read(&app->start, start_sword, 0, &error)) {
        return SDL_SetError("The first sword can't be read. %s", error.message);
    }
    return reset(app);
}

// If something is wrong with the file, the current sword stays.
static void open_file(App *app, const char *path)
{
    const Graph previous = app->graph;
    if (!open_graph(path, &app->graph) || !update_picture(app)) {
        app->graph = previous;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "This file can't be opened", SDL_GetError(), app->window);
        return;
    }
    app->start = app->graph;
    editor_arrange(&app->editor, &app->graph);
    char title[256];
    SDL_snprintf(title, sizeof(title), "%s - Nodraw " NODRAW_VERSION, open_file_name(path));
    SDL_SetWindowTitle(app->window, title);
}

static void handle_event(App *app, const SDL_Event *event)
{
    interface_event(event);
    if (event->type == SDL_EVENT_DROP_FILE) {
        open_file(app, event->drop.data);
    } else if (event->type == SDL_EVENT_USER && event->user.data1 != NULL) {
        open_file(app, event->user.data1);
        SDL_free(event->user.data1);
    }
}

// The checkerboard shows which parts of the picture are transparent.
static void show_picture(const App *app)
{
    // Whole pixels of the screen, or the picture's pixels would get different sizes.
    const float scale = ImGui_GetIO()->DisplayFramebufferScale.x;
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    const float width = ImGui_GetContentRegionAvail().x;
    const float height = SDL_min(width, ImGui_GetIO()->DisplaySize.y / 2);
    const SDL_Texture *picture = app->picture;
    const View view = view_fit((int)(width * scale), (int)(height * scale), picture->w, picture->h);
    const float left = SDL_floorf(corner.x) + view.left / scale;
    const float top = SDL_floorf(corner.y) + view.top / scale;
    const float zoom = view.zoom / scale;

    ImDrawList *list = ImGui_GetWindowDrawList();
    const int size = 4;
    for (int y = 0; y < picture->h; y += size) {
        for (int x = 0; x < picture->w; x += size) {
            const ImU32 grey = (ImU32)(app->brightness + ((x + y) / size % 2 == 0 ? 0 : 16));
            const ImVec2 end = {left + SDL_min(x + size, picture->w) * zoom, top + SDL_min(y + size, picture->h) * zoom};
            ImDrawList_AddRectFilled(list, (ImVec2){left + x * zoom, top + y * zoom}, end, 0xFF000000u | grey * 0x010101u);
        }
    }
    const ImTextureRef texture = {._TexID = (ImTextureID)(uintptr_t)picture};
    const ImVec2 end = {left + picture->w * zoom, top + picture->h * zoom};
    // Dear ImGui smooths all pictures, unless we switch that off around ours.
    const ImGuiPlatformIO *platform = ImGui_GetPlatformIO();
    ImDrawList_AddCallback(list, platform->DrawCallback_SetSamplerNearest);
    ImDrawList_AddImage(list, texture, (ImVec2){left, top}, end);
    ImDrawList_AddCallback(list, platform->DrawCallback_SetSamplerLinear);
    // Moves on to the space below the picture.
    ImGui_Dummy((ImVec2){width, height});
}

static void show_view_switch(App *app)
{
    const bool before = app->all_layers;
    if (ImGui_RadioButton("Output", !app->all_layers)) {
        app->all_layers = false;
    }
    ImGui_SameLine();
    if (ImGui_RadioButton("All layers", app->all_layers)) {
        app->all_layers = true;
    }
    if (app->all_layers != before && !update_picture(app)) {
        app->editor.message = "The picture can't be made.";
    }
}

static void show_panel(App *app, float width)
{
    const ImVec2 window = ImGui_GetIO()->DisplaySize;
    ImGui_SetNextWindowPos((ImVec2){window.x - width, 0}, ImGuiCond_Always);
    ImGui_SetNextWindowSize((ImVec2){width, window.y}, ImGuiCond_Always);
    ImGui_Begin("Sword", NULL, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);
    show_view_switch(app);
    show_picture(app);
    if (ImGui_Button("Open...")) {
        open_ask(app->window);
    }
    ImGui_SameLine();
    if (ImGui_Button("Reset everything")) {
        reset(app);
    }
    // Leaves room for the name.
    ImGui_SetNextItemWidth(ImGui_GetFontSize() * -6);
    ImGui_SliderIntEx("Background", &app->brightness, 0, 239, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui_End();
}

static void draw(App *app)
{
    interface_begin();
    const float width = ImGui_GetIO()->DisplaySize.x;
    const float panel = SDL_min(ImGui_GetFontSize() * 16, width / 2);
    if (show_nodes(&app->editor, &app->graph, width - panel) && !update_picture(app)) {
        app->editor.message = "The picture can't be made.";
    }
    show_panel(app, panel);
    eyedropper_show();

    SDL_SetRenderDrawColor(app->renderer, 26, 26, 32, 255);
    SDL_RenderClear(app->renderer);
    interface_draw(app->renderer);
    eyedropper_read(app->renderer);
    SDL_RenderPresent(app->renderer);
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

    App app = {0};
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    const SDL_Point size = window_size();
    bool opened = false;
    if (SDL_CreateWindowAndRenderer("Nodraw " NODRAW_VERSION, size.x, size.y, flags, &app.window, &app.renderer)) {
        SDL_SetRenderVSync(app.renderer, 1);
        opened = make_first_sword(&app) && interface_start(app.window, app.renderer);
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
    bool running = opened;
    while (running) {
        draw(&app);
        frames--;
        // With nothing left to draw, sleep until something happens.
        SDL_Event event;
        bool happened = frames > 0 ? SDL_PollEvent(&event) : SDL_WaitEvent(&event);
        while (happened) {
            handle_event(&app, &event);
            running = running && event.type != SDL_EVENT_QUIT;
            frames = frames_after_event;
            happened = SDL_PollEvent(&event);
        }
    }

    if (opened) {
        interface_stop();
    }
    SDL_DestroyTexture(app.picture);
    SDL_DestroyRenderer(app.renderer);
    SDL_DestroyWindow(app.window);
    SDL_Quit();
    return opened ? 0 : 1;
}
