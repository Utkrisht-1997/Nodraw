// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PNG_H
#define NODRAW_PNG_H

#include "image.h"

// Replaces any existing file. Returns false if the file can't be written.
bool png_save(const Image *image, const char *path);

#endif
