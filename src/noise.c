// SPDX-License-Identifier: GPL-3.0-or-later
#include "noise.h"

#include "seed.h"

#include <math.h>

// From 0 to 1, but without a corner at either end.
static double ease(double along)
{
    return along * along * (3 - 2 * along);
}

static int wrap(int place, int count)
{
    return count > 0 ? (place % count + count) % count : place;
}

double noise_at(const Noise *noise, Point point)
{
    // The middle of a pixel is at .5, and patches of one pixel must not be a mix of four.
    const double x = (point.x - 0.5) / noise->width, y = (point.y - 0.5) / noise->height;
    const double left = floor(x), top = floor(y);
    const double right = ease(x - left), down = ease(y - top);
    double value = 0;
    for (int i = 0; i < 4; i++) {
        const double share = (i % 2 == 1 ? right : 1 - right) * (i / 2 == 1 ? down : 1 - down);
        const int column = wrap((int)left + i % 2, noise->columns), row = wrap((int)top + i / 2, noise->rows);
        value += share * seed_place(noise->seed, column, row);
    }
    // A mix of random numbers is rarely near 0 or 1, so it is stretched.
    return fmax(0, fmin(1, (value - 0.5) * 1.6 + 0.5));
}
