// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_RECENT_H
#define NODRAW_RECENT_H

// The files that were opened or saved last. They are remembered for the next time.

// Puts a file at the first place.
void recent_add(const char *path);

// For a file that is gone.
void recent_remove(const char *path);

// Returns the path of the file at this place, beginning with 0, or NULL if there are fewer. It belongs to the list.
const char *recent_get(int place);

void recent_clear(void);

#endif
