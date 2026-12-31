// SPDX-License-Identifier: GPL-3.0-or-later
#include "shade.h"

#include <math.h>

// The direction in which the dome faces the viewer. Its length is 1.
static Light dome_direction(Dome dome, Point point)
{
    double x = 2 * (point.x - dome.middle.x) / dome.width, y = 2 * (point.y - dome.middle.y) / dome.height;
    // Corners of the shapes can be outside of the dome. They face the same way as its edge.
    const double far = fmax(1, hypot(x, y));
    x /= far;
    y /= far;
    const double z = sqrt(fmax(0, 1 - x * x - y * y)) / fmin(dome.width, dome.height);
    x /= dome.width;
    y /= dome.height;
    const double length = sqrt(x * x + y * y + z * z);
    return (Light){x / length, y / length, z / length};
}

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

    Light facing = {-slope_x, -slope_y, 1};
    const double share = surface.dome.share;
    if (share > 0) {
        const Light dome = dome_direction(surface.dome, point);
        const double own = (1 - share) / sqrt(slope_x * slope_x + slope_y * slope_y + 1);
        facing.x = own * facing.x + share * dome.x;
        facing.y = own * facing.y + share * dome.y;
        facing.z = own * facing.z + share * dome.z;
    }
    const double facing_length = sqrt(facing.x * facing.x + facing.y * facing.y + facing.z * facing.z);
    const double light_length = sqrt(light.x * light.x + light.y * light.y + light.z * light.z);
    if (light_length == 0 || facing_length == 0) {
        return 0;
    }
    const double match = facing.x * light.x + facing.y * light.y + facing.z * light.z;
    const double brightness = match / (facing_length * light_length);

    const int step = (int)floor(brightness * steps);
    return step < 0 ? 0 : step >= steps ? steps - 1 : step;
}
