// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_DRAW_H
#define NODRAW_DRAW_H

#include "image.h"
#include "shape.h"

// Colours every pixel whose middle is inside the shape. Other pixels are kept.
void draw_shape(Image *image, const Shape *shape, Color color);

#endif
