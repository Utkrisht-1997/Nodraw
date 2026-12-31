// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_EXAMPLES_H
#define NODRAW_EXAMPLES_H

#include <stdbool.h>

// A drawing from the folder examples, which is a part of the program.
typedef struct {
    const char *name, *text;
    bool line_after; // In the menu.
} Example;

// The first one is what a new window shows. After the last one comes one without a name.
extern const Example examples[];

// In front of the name of an example, this is used instead of the path of a file.
#define EXAMPLE_PATH "example:/"

#endif
