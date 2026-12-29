// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_OUTLINE_H
#define NODRAW_OUTLINE_H

#include "image.h"

// Colours every transparent pixel directly beside, above or below a filled one.
// Returns false, without changing the image, if memory runs out.
bool outline_add(Image *image, Color color);

#endif
