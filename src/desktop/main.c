// SPDX-License-Identifier: GPL-3.0-or-later
#include "interface.h"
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

static SDL_Texture *make_sword(SDL_Renderer *renderer)
{
    Graph graph;
    ReadError error;
    Image image;
    if (!graph_read(&graph, start_sword, 0, &error) || !graph_run(&graph, graph.count - 1, &image)) {
        SDL_SetError("The first sword can't be made. %s", error.message);
        return NULL;
    }
    SDL_Texture *texture = make_texture(renderer, &image);
    image_free(&image);
    return texture;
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
static int show_panel(int *brightness)
{
    const ImVec2 window = ImGui_GetIO()->DisplaySize;
    const float width = SDL_min(ImGui_GetFontSize() * 20, window.x / 2);
    ImGui_SetNextWindowPos((ImVec2){window.x - width, 0}, ImGuiCond_Always);
    ImGui_SetNextWindowSize((ImVec2){width, window.y}, ImGuiCond_Always);
    ImGui_Begin("Picture", NULL, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);
    ImGui_SliderIntEx("Background", brightness, 0, 239, "%d", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui_Button("Reset")) {
        *brightness = START_BRIGHTNESS;
    }
    ImGui_End();
    return (int)(width * ImGui_GetIO()->DisplayFramebufferScale.x);
}

static void draw(SDL_Renderer *renderer, SDL_Texture *picture, int *brightness)
{
    interface_begin();
    const int panel = show_panel(brightness);

    SDL_SetRenderDrawColor(renderer, 38, 38, 46, 255);
    SDL_RenderClear(renderer);

    int width = 0, height = 0;
    SDL_GetCurrentRenderOutputSize(renderer, &width, &height);
    const View view = view_fit(width - panel, height, picture->w, picture->h);
    draw_checkerboard(renderer, view, picture->w, picture->h, *brightness);
    const SDL_FRect area = {
        (float)view.left, (float)view.top, (float)(picture->w * view.zoom), (float)(picture->h * view.zoom),
    };
    SDL_RenderTexture(renderer, picture, NULL, &area);
    interface_draw(renderer);
    SDL_RenderPresent(renderer);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        show_error();
        return 1;
    }

    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    SDL_Texture *picture = NULL;
    if (SDL_CreateWindowAndRenderer("Nodraw " NODRAW_VERSION, 1280, 720, flags, &window, &renderer)) {
        SDL_SetRenderVSync(renderer, 1);
        picture = make_sword(renderer);
    }
    const bool opened = picture != NULL && interface_start(window, renderer);
    if (!opened) {
        show_error();
    }

    int brightness = START_BRIGHTNESS;
    // The interface handles about one key or click per frame, so fast typing needs several.
    const int frames_after_event = 20;
    int frames = frames_after_event;
    bool running = opened;
    while (running) {
        draw(renderer, picture, &brightness);
        frames--;
        // With nothing left to draw, sleep until something happens.
        SDL_Event event;
        bool happened = frames > 0 ? SDL_PollEvent(&event) : SDL_WaitEvent(&event);
        while (happened) {
            interface_event(&event);
            running = running && event.type != SDL_EVENT_QUIT;
            frames = frames_after_event;
            happened = SDL_PollEvent(&event);
        }
    }

    if (opened) {
        interface_stop();
    }
    SDL_DestroyTexture(picture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return opened ? 0 : 1;
}
