// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_HELP_EXAMPLE_H
#define NODRAW_HELP_EXAMPLE_H

#include "help.h"

#include <SDL3/SDL.h>

// Shows the example of a page: what goes into the node, its settings, and what comes out. The user can change the
// settings, and the pictures follow. Restarts makes it as it was at first.
void help_example_show(SDL_Renderer *renderer, const HelpPage *page, bool restarts);

// Frees its pictures. Must be called before the renderer is gone.
void help_example_clear(void);

#endif
