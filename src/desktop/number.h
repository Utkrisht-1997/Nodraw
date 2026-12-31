// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_NUMBER_H
#define NODRAW_NUMBER_H

#include <stdbool.h>

// What a number can be. Usual is how far it mostly goes, which decides how fast it changes. Zero is shown instead of
// the number 0, unless it is NULL.
typedef struct {
    double low, high, usual;
    const char *format, *zero;
    bool decimals;
} NumberInfo;

// Shows a number, which grows if the user drags it to the right. A click lets the user type it. Returns true if it
// has changed.
bool show_number(const char *id, const NumberInfo *info, double *value);

// Gives the mouse back after a drag. Must be called in every frame, because the number itself may be gone.
void number_let_go(void);

#endif
