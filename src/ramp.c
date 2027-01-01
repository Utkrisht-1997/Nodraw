// SPDX-License-Identifier: GPL-3.0-or-later
#include "ramp.h"

#include "part.h"

#include <math.h>

int ramp_setting(int shade)
{
    static const int first[] = {RAMP_DARK_2, RAMP_DARK_1, RAMP_COLOR, RAMP_LIGHT_1};
    return shade < -2 ? RAMP_DARK_3 - 3 - shade : shade > 1 ? RAMP_LIGHT_2 - 2 + shade : first[shade + 2];
}

static Color to_color(double value)
{
    const int number = (int)value;
    return (Color){(uint8_t)(number >> 16), (uint8_t)(number >> 8), (uint8_t)number, 255};
}

static Color mix(Color a, Color b, double part)
{
    return (Color){(uint8_t)lround(a.r + (b.r - a.r) * part), (uint8_t)lround(a.g + (b.g - a.g) * part),
        (uint8_t)lround(a.b + (b.b - a.b) * part), 255};
}

Ramp ramp_make(const double *settings)
{
    Ramp ramp = {true, (int)settings[RAMP_DARKS], (int)settings[RAMP_LIGHTS], {{0}}};
    Color made[PALETTE_SHADES];
    color_shades(to_color(settings[RAMP_COLOR]), made);
    for (int i = -ramp.darks; i <= ramp.lights; i++) {
        const double own = settings[ramp_setting(i)];
        // However many there are, they go evenly to the same darkest and brightest one. A single dark one is less dark.
        const double dark = ramp.darks > 1 ? -2.0 * i / ramp.darks : 1;
        const Color shade = i == 0 ? made[2]
            : i > 0                ? mix(made[2], made[3], (double)i / ramp.lights)
            : dark <= 1            ? mix(made[2], made[1], dark)
                                   : mix(made[1], made[0], dark - 1);
        ramp.colors[ramp.darks + i] = own >= 0 ? to_color(own) : shade;
    }
    return ramp;
}

int ramp_step(const Ramp *ramp, double brightness)
{
    // With two dark shades and a light one, each has a quarter, as in the palettes of the materials.
    const double color = 0.5, light = 0.75;
    if (brightness < color) {
        return (int)floor(fmax(brightness, 0) / color * ramp->darks);
    }
    const int more = brightness < light ? 0 : 1 + (int)floor((brightness - light) / (1 - light) * ramp->lights);
    return ramp->darks + (more < ramp->lights ? more : ramp->lights);
}

int ramp_jump(const Ramp *ramp)
{
    return (int)fmax(lround((ramp->darks + ramp->lights) / 3.0), 1);
}
