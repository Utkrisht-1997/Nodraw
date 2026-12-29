// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"
#include "run.h"
#include "view.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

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
static void draw_checkerboard(SDL_Renderer *renderer, View view, int width, int height)
{
    const int size = 4;
    for (int y = 0; y < height; y += size) {
        for (int x = 0; x < width; x += size) {
            const Uint8 grey = (x + y) / size % 2 == 0 ? 92 : 108;
            const SDL_FRect square = {
                (float)(view.left + x * view.zoom), (float)(view.top + y * view.zoom),
                (float)(SDL_min(size, width - x) * view.zoom), (float)(SDL_min(size, height - y) * view.zoom),
            };
            SDL_SetRenderDrawColor(renderer, grey, grey, grey, 255);
            SDL_RenderFillRect(renderer, &square);
        }
    }
}

static void draw(SDL_Renderer *renderer, SDL_Texture *picture)
{
    SDL_SetRenderDrawColor(renderer, 38, 38, 46, 255);
    SDL_RenderClear(renderer);

    int width = 0, height = 0;
    SDL_GetCurrentRenderOutputSize(renderer, &width, &height);
    const View view = view_fit(width, height, picture->w, picture->h);
    draw_checkerboard(renderer, view, picture->w, picture->h);
    const SDL_FRect area = {
        (float)view.left, (float)view.top, (float)(picture->w * view.zoom), (float)(picture->h * view.zoom),
    };
    SDL_RenderTexture(renderer, picture, NULL, &area);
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
        picture = make_sword(renderer);
    }
    const bool opened = picture != NULL;
    if (!opened) {
        show_error();
    }

    bool running = opened;
    while (running) {
        draw(renderer, picture);
        // Sleeps until something happens, so an idle window uses no processor time.
        SDL_Event event;
        SDL_WaitEvent(&event);
        do {
            running = running && event.type != SDL_EVENT_QUIT;
        } while (SDL_PollEvent(&event));
    }

    SDL_DestroyTexture(picture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return opened ? 0 : 1;
}
