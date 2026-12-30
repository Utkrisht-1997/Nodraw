// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_EYEDROPPER_H
#define NODRAW_EYEDROPPER_H

#include <SDL3/SDL.h>
#include <stdbool.h>

// Waits for a click anywhere in the window. The target is a number that only one
// color setting has, so that it gets the color and no other.
void eyedropper_start(unsigned int target);

// Gives this target its new color once, as red * 65536 + green * 256 + blue.
bool eyedropper_take(unsigned int target, double *value);

// Shows the color next to the mouse. Call it after everything else in the frame.
void eyedropper_show(void);

// Looks at the pixel below the mouse. Call it after drawing, before the window shows it.
void eyedropper_read(SDL_Renderer *renderer);

#endif
