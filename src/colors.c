// SPDX-License-Identifier: GPL-3.0-or-later
#include "colors.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// A color as people see it: how bright it is, how green or red, and how blue or yellow. The same distance looks like
// the same difference everywhere. This is Oklab, by Bjorn Ottosson, who gave it away for any use.
typedef struct {
    double bright, red, yellow;
} Seen;

static double to_linear(int part)
{
    const double value = part / 255.0;
    return value <= 0.04045 ? value / 12.92 : pow((value + 0.055) / 1.055, 2.4);
}

static Seen see(int color)
{
    const double r = to_linear(color / 65536), g = to_linear(color / 256 % 256), b = to_linear(color % 256);
    const double l = cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return (Seen){0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
        1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
        0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

static int to_number(Color color)
{
    return color.r * 65536 + color.g * 256 + color.b;
}

void colors_limit(const Graph *graph, Image *image)
{
    if (graph->only_offered) {
        return;
    }
    Seen seen[GRAPH_MAX_COLORS];
    for (int i = 0; i < graph->color_count; i++) {
        seen[i] = see(graph->colors[i]);
    }
    // Neighbors often have the same color, so it isn't searched again.
    int last = -1, best = 0;
    for (int i = 0; graph->color_count > 0 && i < image->width * image->height; i++) {
        Color *pixel = &image->pixels[i];
        const int color = to_number(*pixel);
        if (pixel->a == 0) {
            continue;
        }
        if (color != last) {
            const Seen own = see(color);
            double least = INFINITY;
            for (int j = 0; j < graph->color_count; j++) {
                const double away = hypot(hypot(own.bright - seen[j].bright, own.red - seen[j].red),
                    own.yellow - seen[j].yellow);
                best = away < least ? graph->colors[j] : best;
                least = fmin(least, away);
            }
            last = color;
        }
        *pixel = (Color){(uint8_t)(best / 65536), (uint8_t)(best / 256 % 256), (uint8_t)(best % 256), pixel->a};
    }
}

bool colors_add(Graph *graph, int color)
{
    for (int i = 0; i < graph->color_count; i++) {
        if (graph->colors[i] == color) {
            return false;
        }
    }
    if (graph->color_count >= GRAPH_MAX_COLORS) {
        return false;
    }
    graph->colors[graph->color_count++] = color;
    return true;
}

void colors_remove(Graph *graph, int index)
{
    graph->color_count--;
    memmove(&graph->colors[index], &graph->colors[index + 1], (size_t)(graph->color_count - index) * sizeof(int));
}

void colors_collect(Graph *graph, const Image *image)
{
    for (int i = 0; i < image->width * image->height; i++) {
        if (image->pixels[i].a > 0) {
            colors_add(graph, to_number(image->pixels[i]));
        }
    }
}

bool colors_read(Graph *graph, const char *text)
{
    int colors[GRAPH_MAX_COLORS], count = 0;
    while (*text != '\0') {
        if (isspace((unsigned char)*text)) {
            text++;
            continue;
        }
        text += *text == '#';
        int color = 0, digits = 0;
        for (; isxdigit((unsigned char)*text); text++, digits++) {
            const int letter = tolower((unsigned char)*text);
            color = digits < 6 ? color * 16 + (letter <= '9' ? letter - '0' : letter - 'a' + 10) : color;
        }
        if (digits != 6 || (*text != '\0' && !isspace((unsigned char)*text)) || count == GRAPH_MAX_COLORS) {
            return false;
        }
        colors[count++] = color;
    }
    if (count == 0) {
        return false;
    }
    graph->color_count = 0;
    for (int i = 0; i < count; i++) {
        colors_add(graph, colors[i]);
    }
    return true;
}

int colors_write(const Graph *graph, char *text, size_t size)
{
    int length = 0;
    for (int i = 0; i < graph->color_count; i++) {
        const bool room = (size_t)length < size;
        length += snprintf(room ? text + length : NULL, room ? size - (size_t)length : 0, "%06x\n",
            (unsigned)graph->colors[i]);
    }
    return length;
}
