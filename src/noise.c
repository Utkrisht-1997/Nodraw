// SPDX-License-Identifier: GPL-3.0-or-later
#include "noise.h"

#include "seed.h"

#include <math.h>

// From 0 to 1, but without a corner at either end.
static double ease(double along)
{
    return along * along * (3 - 2 * along);
}

double noise_at(const Noise *noise, Point point)
{
    // The middle of a pixel is at .5, and patches of one pixel must not be a mix of four.
    const double x = (point.x - 0.5) / noise->width, y = (point.y - 0.5) / noise->height;
    const double left = floor(x), top = floor(y);
    const double right = ease(x - left), down = ease(y - top);
    double value = 0;
    for (int i = 0; i < 4; i++) {
        const int column = i % 2, row = i / 2;
        const double share = (column == 1 ? right : 1 - right) * (row == 1 ? down : 1 - down);
        value += share * seed_place(noise->seed, (int)left + column, (int)top + row);
    }
    // A mix of random numbers is rarely near 0 or 1, so it is stretched.
    return fmax(0, fmin(1, (value - 0.5) * 1.6 + 0.5));
}
