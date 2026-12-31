// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_WINDOWS_H
#define NODRAW_WINDOWS_H

#include <stdbool.h>

// The windows that can be dragged, resized and hidden.
typedef enum {
    WINDOW_NODES,
    WINDOW_PICTURE,
    WINDOW_ANIMATION,
    WINDOW_PALETTE,
    WINDOW_VARIATIONS,
    WINDOW_INSPECTOR,
    WINDOW_HELP,
    WINDOW_COUNT,
} WindowKind;

// Where they were the last time, or where they are at first. Must be called before the first frame.
void windows_start(void);

// Remembers where they are, for the next time.
void windows_stop(void);

// Puts every window back to its first place, in the next frame.
void windows_reset(void);

// Makes the picture larger while the user paints, and gives the nodes their place back afterwards. Both sizes are those
// that the user made last. Only does that if the picture is next to the nodes. Not at once, because a click must not
// move what is under the mouse. Returns true while it still has to wait.
bool windows_let_paint(bool paints);

// Must be called at the beginning of every frame, before the library begins it.
void windows_prepare(void);

// Makes the space that the windows share. Must come before them.
void windows_show_space(void);

const char *windows_name(WindowKind window);

bool windows_is_open(WindowKind window);
void windows_set_open(WindowKind window, bool open);

// Opens it, and puts it in front of the others in the next frame.
void windows_bring(WindowKind window);

// Returns whether there is something to draw. If so, windows_end must follow.
bool windows_begin(WindowKind window);
void windows_end(void);

#endif
