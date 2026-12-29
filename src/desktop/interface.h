// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_INTERFACE_H
#define NODRAW_INTERFACE_H

#include <SDL3/SDL.h>

// Buttons and sliders, made with Dear ImGui. Call interface_stop before
// freeing the window and renderer.
bool interface_start(SDL_Window *window, SDL_Renderer *renderer);
void interface_stop(void);

// Tells the interface about the mouse and keyboard.
void interface_event(const SDL_Event *event);

// Every frame: begin, then all buttons and sliders, then draw.
void interface_begin(void);
void interface_draw(SDL_Renderer *renderer);

#endif
