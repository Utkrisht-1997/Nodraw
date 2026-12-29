// SPDX-License-Identifier: GPL-3.0-or-later
#include "interface.h"
#include "open.h"
#include "read.h"
#include "run.h"
#include "settings.h"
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
    "final  = Outline image\n";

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
        // Without this, enlarging the picture would blur it.
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    }
    return texture;
}

// Reset goes back to the start graph: the first sword, or the last opened file.
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Graph graph, start;
    SDL_Texture *picture;
    int brightness;
} App;

// Returns false, keeping the old picture, if the graph can't make one.
static bool update_picture(App *app)
{
    Image image;
    if (!graph_run(&app->graph, app->graph.count - 1, &image)) {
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
    app->graph = app->start;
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

// Shows which parts of the picture are transparent.
static void draw_checkerboard(SDL_Renderer *renderer, View view, int width, int height, int brightness)
{
    const int size = 4;
    for (int y = 0; y < height; y += size) {
        for (int x = 0; x < width; x += size) {
            const int grey = (x + y) / size % 2 == 0 ? brightness : brightness + 16;
            const SDL_FRect square = {
                (float)(view.left + x * view.zoom), (float)(view.top + y * view.zoom),
                (float)(SDL_min(size, width - x) * view.zoom), (float)(SDL_min(size, height - y) * view.zoom),
            };
            SDL_SetRenderDrawColor(renderer, (Uint8)grey, (Uint8)grey, (Uint8)grey, 255);
            SDL_RenderFillRect(renderer, &square);
        }
    }
}

// Returns the panel's width, so that the picture can stay out of its way.
static int show_panel(App *app)
{
    const ImVec2 window = ImGui_GetIO()->DisplaySize;
    const float width = SDL_min(ImGui_GetFontSize() * 20, window.x / 2);
    ImGui_SetNextWindowPos((ImVec2){window.x - width, 0}, ImGuiCond_Always);
    ImGui_SetNextWindowSize((ImVec2){width, window.y}, ImGuiCond_Always);
    ImGui_Begin("Sword", NULL, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);
    if (ImGui_Button("Open...")) {
        open_ask(app->window);
    }
    // Leaves the same room for names everywhere, so that the sliders line up.
    ImGui_PushItemWidth(ImGui_GetFontSize() * -6);
    if (show_settings(&app->graph)) {
        update_picture(app);
    }
    ImGui_SeparatorText("View");
    ImGui_SliderIntEx("Background", &app->brightness, 0, 239, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui_PopItemWidth();
    if (ImGui_Button("Reset everything")) {
        reset(app);
    }
    ImGui_End();
    return (int)(width * ImGui_GetIO()->DisplayFramebufferScale.x);
}

static void draw(App *app)
{
    interface_begin();
    const int panel = show_panel(app);
    SDL_Renderer *renderer = app->renderer;
    SDL_Texture *picture = app->picture;

    SDL_SetRenderDrawColor(renderer, 38, 38, 46, 255);
    SDL_RenderClear(renderer);

    int width = 0, height = 0;
    SDL_GetCurrentRenderOutputSize(renderer, &width, &height);
    const View view = view_fit(width - panel, height, picture->w, picture->h);
    draw_checkerboard(renderer, view, picture->w, picture->h, app->brightness);
    const SDL_FRect area = {
        (float)view.left, (float)view.top, (float)(picture->w * view.zoom), (float)(picture->h * view.zoom),
    };
    SDL_RenderTexture(renderer, picture, NULL, &area);
    interface_draw(renderer);
    SDL_RenderPresent(renderer);
}

int main(int argc, char **argv)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        show_error();
        return 1;
    }

    App app = {0};
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    bool opened = false;
    if (SDL_CreateWindowAndRenderer("Nodraw " NODRAW_VERSION, 1280, 720, flags, &app.window, &app.renderer)) {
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
