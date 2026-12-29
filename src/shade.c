// SPDX-License-Identifier: GPL-3.0-or-later
#include "shade.h"

#include <math.h>

int shade_step(Surface surface, const Shape *shape, Point point, Light light, int steps)
{
    // Compare the height a little to each side to find how steep the surface is.
    const double gap = 0.01;
    const double left = surface_height(surface, shape, point_move(point, -gap, 0));
    const double right = surface_height(surface, shape, point_move(point, gap, 0));
    const double above = surface_height(surface, shape, point_move(point, 0, -gap));
    const double below = surface_height(surface, shape, point_move(point, 0, gap));
    const double slope_x = (right - left) / (2 * gap);
    const double slope_y = (below - above) / (2 * gap);

    // The direction the surface faces is (-slope_x, -slope_y, 1).
    const double facing_length = sqrt(slope_x * slope_x + slope_y * slope_y + 1);
    const double light_length = sqrt(light.x * light.x + light.y * light.y + light.z * light.z);
    if (light_length == 0) {
        return 0;
    }
    const double match = -slope_x * light.x - slope_y * light.y + light.z;
    const double brightness = match / (facing_length * light_length);

    const int step = (int)floor(brightness * steps);
    return step < 0 ? 0 : step >= steps ? steps - 1 : step;
}
