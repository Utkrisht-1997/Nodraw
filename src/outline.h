// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_OUTLINE_H
#define NODRAW_OUTLINE_H

#include "image.h"

// Colours every transparent pixel directly beside, above or below a filled one.
// Returns false, without changing the image, if memory runs out.
bool outline_add(Image *image, Color color);

// Clears filled pixels that touch the rest of the art at one corner or not at
// all. Use it before outline_add. Returns false in the same case.
bool loose_pixels_remove(Image *image);

#endif
