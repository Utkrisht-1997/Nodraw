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

// The same for drawings that were imported as a node. This list is longer, and the menu doesn't show it. A drawing only
// has the names of these files, because their folders are nobody else's business.
void recent_add_imported(const char *path);

// Returns the last imported file with this name that is still there, or NULL. It belongs to the list.
const char *recent_find_imported(const char *name);

#endif
