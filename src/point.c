// SPDX-License-Identifier: GPL-3.0-or-later
#include "point.h"

#include <math.h>

static const double PI = 3.14159265358979323846;

Point point_move(Point point, double right, double down)
{
    return (Point){point.x + right, point.y + down};
}

Point point_rotate(Point point, Point center, double degrees)
{
    const double radians = degrees * PI / 180.0;
    const double c = cos(radians);
    const double s = sin(radians);
    const double x = point.x - center.x;
    const double y = point.y - center.y;
    return (Point){center.x + x * c - y * s, center.y + x * s + y * c};
}
