// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_HELP_H
#define NODRAW_HELP_H

#include <stdbool.h>
#include <stddef.h>

#define HELP_MAX_PAGES 64

// A page of docs/help.md, with the lines below its title.
typedef struct {
    const char *title;
    const char *const *lines;
    int count;
} HelpPage;

// Returns how many pages there are, and gives all of them.
int help_pages(const HelpPage **pages);

// Returns the number of the page with this title, or -1.
int help_find(const char *title);

// Whether all of these words are on the page, in any order. Large and small letters are the same.
bool help_has_words(const HelpPage *page, const char *words);

// Copies the drawing of the example. Returns false if the page has none, or if there is no room for it.
bool help_example(const HelpPage *page, char *drawing, size_t size);

#endif
