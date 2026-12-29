// SPDX-License-Identifier: GPL-3.0-or-later
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

// A program without a console has nowhere else to show a message.
static void show_error(void)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Nodraw can't start", SDL_GetError(), NULL);
}

static void draw(SDL_Renderer *renderer)
{
    SDL_SetRenderDrawColor(renderer, 38, 38, 46, 255);
    SDL_RenderClear(renderer);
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
    const bool opened = SDL_CreateWindowAndRenderer("Nodraw " NODRAW_VERSION, 1280, 720, flags, &window, &renderer);
    if (!opened) {
        show_error();
    }

    bool running = opened;
    while (running) {
        draw(renderer);
        // Sleeps until something happens, so an idle window uses no processor time.
        SDL_Event event;
        SDL_WaitEvent(&event);
        do {
            running = running && event.type != SDL_EVENT_QUIT;
        } while (SDL_PollEvent(&event));
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return opened ? 0 : 1;
}
