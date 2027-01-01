// SPDX-License-Identifier: GPL-3.0-or-later
#include "shade.h"

#include <math.h>

// The direction in which the dome faces the viewer. Its length is 1.
static Light dome_direction(Surface surface, Point point)
{
    const Dome dome = surface.dome;
    const double x = 2 * (point.x - dome.middle.x) / dome.width, y = 2 * (point.y - dome.middle.y) / dome.height;
    const double far = hypot(x, y), gap = 0.0001;
    // Corners of the shapes can be outside of the dome. They face the same way as its edge.
    const double depth = fmax(1 - far, gap);
    surface.size = dome.size;
    const double rise = (surface_rise(surface, depth + gap) - surface_rise(surface, depth - gap)) / (2 * gap);
    // In the exact middle, there is no direction to the edge.
    const double slope = far > 0 ? rise * fmin(dome.width, dome.height) / far : 0;
    const Light facing = {slope * x / dome.width, slope * y / dome.height, 1};
    const double length = sqrt(facing.x * facing.x + facing.y * facing.y + 1);
    return (Light){facing.x / length, facing.y / length, 1 / length};
}

Light shade_facing(Surface surface, const Shape *shape, Point point)
{
    // Compare the height a little to each side to find how steep the surface is.
    const double gap = 0.01;
    double slope_x = 0, slope_y = 0;
    // Backgrounds are mostly flat, and measuring would take long there.
    if (surface.kind != SURFACE_FLAT || surface.bumps.amount > 0) {
        const double left = surface_height(surface, shape, point_move(point, -gap, 0));
        const double right = surface_height(surface, shape, point_move(point, gap, 0));
        const double above = surface_height(surface, shape, point_move(point, 0, -gap));
        const double below = surface_height(surface, shape, point_move(point, 0, gap));
        slope_x = (right - left) / (2 * gap);
        slope_y = (below - above) / (2 * gap);
    }

    Light facing = {-slope_x, -slope_y, 1};
    const double share = surface.dome.share;
    if (share > 0) {
        const Light dome = dome_direction(surface, point);
        const double own = (1 - share) / sqrt(slope_x * slope_x + slope_y * slope_y + 1);
        facing.x = own * facing.x + share * dome.x;
        facing.y = own * facing.y + share * dome.y;
        facing.z = own * facing.z + share * dome.z;
    }
    return facing;
}

double shade_brightness(Light facing, Light light)
{
    const double facing_length = sqrt(facing.x * facing.x + facing.y * facing.y + facing.z * facing.z);
    const double light_length = sqrt(light.x * light.x + light.y * light.y + light.z * light.z);
    if (light_length == 0 || facing_length == 0) {
        return 0;
    }
    const double match = facing.x * light.x + facing.y * light.y + facing.z * light.z;
    return match / (facing_length * light_length);
}

int shade_step(Light facing, Light light, int steps)
{
    const int step = (int)floor(shade_brightness(facing, light) * steps);
    return step < 0 ? 0 : step >= steps ? steps - 1 : step;
}
