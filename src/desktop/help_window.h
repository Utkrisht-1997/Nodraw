// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_HELP_WINDOW_H
#define NODRAW_HELP_WINDOW_H

// Opens the window with the help. Title is the name of a page, or NULL to stay at the one that was open last.
void help_window_open(const char *title);

// Shows the search, the names of the pages and one page, in the current window.
void help_window_show(void);

#endif
