// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_BEND_H
#define NODRAW_BEND_H

#include "shape.h"

// A joint, such as a knee.
typedef struct {
    Point point;
    Point away; // One pixel in the direction of the side that moves.
    double degrees;
} Joint;

// Whether the joint is inside of this shape. Holes and rough edges don't matter.
bool joint_is_in(const Joint *joint, const Shape *shape);

// Whether the middle of the shape is on the side that moves.
bool joint_moves(const Joint *joint, const Shape *shape);

// Returns a copy where one side is turned around the joint, and the other one stays. The edge is round in between.
Shape joint_bend(const Joint *joint, const Shape *shape);

#endif
