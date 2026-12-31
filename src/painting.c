// SPDX-License-Identifier: GPL-3.0-or-later
#include "painting.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static Painting **paintings;
static int painting_count, painting_room;

const Painting *painting_get(int number)
{
    static const Painting empty = {0};
    return number > 0 && number <= painting_count ? paintings[number - 1] : &empty;
}

Color painting_color(const Painting *painting, int x, int y)
{
    const int column = x - painting->left, row = y - painting->top;
    const bool inside = column >= 0 && row >= 0 && column < painting->width && row < painting->height;
    return inside ? painting->pixels[row * painting->width + column] : (Color){0};
}

bool painting_contains(const Painting *painting, Point point)
{
    // Far away, a double doesn't fit in an int.
    return fabs(point.x) < 1e6 && fabs(point.y) < 1e6
        && painting_color(painting, (int)floor(point.x), (int)floor(point.y)).a > 0;
}

// Makes a painting of all pixels in this area that aren't transparent, without empty rows and columns around them.
static bool cut_out(Painting *painting, const Painting *from, int left, int top, int right, int bottom)
{
    int first_x = right, first_y = bottom, last_x = left - 1, last_y = top - 1;
    for (int y = top; y < bottom; y++) {
        for (int x = left; x < right; x++) {
            if (painting_color(from, x, y).a >= 128) {
                first_x = x < first_x ? x : first_x;
                last_x = x > last_x ? x : last_x;
                first_y = y < first_y ? y : first_y;
                last_y = y;
            }
        }
    }
    *painting = (Painting){first_x, first_y, last_x - first_x + 1, last_y - first_y + 1, NULL, NULL};
    if (last_x < left) {
        *painting = (Painting){0};
        return true;
    }
    if (painting->width > PAINTING_MAX_SIZE || painting->height > PAINTING_MAX_SIZE) {
        return false;
    }
    painting->pixels = malloc((size_t)painting->width * (size_t)painting->height * sizeof(Color));
    for (int i = 0; painting->pixels != NULL && i < painting->width * painting->height; i++) {
        const Color color = painting_color(from, first_x + i % painting->width, first_y + i / painting->width);
        painting->pixels[i] = color.a >= 128 ? (Color){color.r, color.g, color.b, 255} : (Color){0};
    }
    return painting->pixels != NULL;
}

// Takes over the pixels, and frees them if there is no room.
static int keep(Painting painting)
{
    if (painting_count == painting_room) {
        const int room = painting_room * 2 + 16;
        Painting **larger = realloc(paintings, (size_t)room * sizeof(Painting *));
        paintings = larger != NULL ? larger : paintings;
        painting_room = larger != NULL ? room : painting_room;
    }
    Painting *kept = painting_count < painting_room ? malloc(sizeof(Painting)) : NULL;
    if (kept == NULL) {
        free(painting.pixels);
        return -1;
    }
    *kept = painting;
    paintings[painting_count++] = kept;
    return painting_count;
}

int painting_add(int left, int top, int width, int height, const Color *pixels)
{
    // It is only read.
    const Painting from = {left, top, width, height, (Color *)pixels, NULL};
    Painting painting;
    if (!cut_out(&painting, &from, left, top, left + width, top + height)) {
        return -1;
    }
    if (painting.width == 0) {
        return 0;
    }
    const size_t size = (size_t)painting.width * (size_t)painting.height * sizeof(Color);
    for (int i = 0; i < painting_count; i++) {
        const Painting *other = paintings[i];
        if (other->left == painting.left && other->top == painting.top && other->width == painting.width
            && other->height == painting.height && memcmp(other->pixels, painting.pixels, size) == 0) {
            free(painting.pixels);
            return i + 1;
        }
    }
    return keep(painting);
}

int painting_copy(int number)
{
    const Painting *from = painting_get(number);
    Painting copy;
    return cut_out(&copy, from, from->left, from->top, from->left + from->width, from->top + from->height)
        ? keep(copy) : -1;
}

bool painting_draw(int number, int x, int y, Color color)
{
    if (number < 1 || number > painting_count || abs(x) > PAINTING_MAX_SIZE || abs(y) > PAINTING_MAX_SIZE) {
        return false;
    }
    Painting *painting = paintings[number - 1];
    const bool inside = x >= painting->left && y >= painting->top && x < painting->left + painting->width
        && y < painting->top + painting->height;
    if (inside && color.a > 0) {
        painting->pixels[(y - painting->top) * painting->width + x - painting->left] = color;
    } else if (inside || color.a > 0) {
        // The size may change. A painting of only the new pixel goes on top of what is there.
        Painting larger, all = *painting;
        const bool empty = painting->width == 0;
        all.left = empty || x < painting->left ? x : painting->left;
        all.top = empty || y < painting->top ? y : painting->top;
        const int right = empty || x >= painting->left + painting->width ? x + 1 : painting->left + painting->width;
        const int bottom = empty || y >= painting->top + painting->height ? y + 1 : painting->top + painting->height;
        all.width = right - all.left;
        all.height = bottom - all.top;
        all.pixels = calloc((size_t)all.width * (size_t)all.height, sizeof(Color));
        if (all.pixels == NULL) {
            return false;
        }
        for (int i = 0; i < all.width * all.height; i++) {
            const int column = all.left + i % all.width, row = all.top + i / all.width;
            all.pixels[i] = column == x && row == y ? color : painting_color(painting, column, row);
        }
        const bool made = cut_out(&larger, &all, all.left, all.top, right, bottom);
        free(all.pixels);
        if (!made) {
            return false;
        }
        free(painting->pixels);
        free(painting->depths);
        *painting = larger;
        return true;
    }
    free(painting->depths);
    painting->depths = NULL;
    return true;
}

int painting_fill(int number, int x, int y, Color color, int left, int top, int right, int bottom)
{
    const Painting *from = painting_get(number);
    const bool empty = from->width == 0;
    left = empty || left < from->left ? left : from->left;
    top = empty || top < from->top ? top : from->top;
    right = empty || right > from->left + from->width ? right : from->left + from->width;
    bottom = empty || bottom > from->top + from->height ? bottom : from->top + from->height;
    const int width = right - left, height = bottom - top;
    if (x < left || y < top || x >= right || y >= bottom || width > 4 * PAINTING_MAX_SIZE
        || height > 4 * PAINTING_MAX_SIZE) {
        return -1;
    }
    Color *pixels = malloc((size_t)width * (size_t)height * sizeof(Color));
    // Each pixel is in there at most once, because it has its new color before it comes in.
    int *waiting = malloc((size_t)width * (size_t)height * sizeof(int));
    int count = 0, filled = -1;
    if (pixels != NULL && waiting != NULL) {
        for (int i = 0; i < width * height; i++) {
            pixels[i] = painting_color(from, left + i % width, top + i / width);
        }
        const int start = (y - top) * width + x - left;
        const Color old = pixels[start];
        if (memcmp(&old, &color, sizeof(old)) != 0) {
            pixels[start] = color;
            waiting[count++] = start;
        }
        while (count > 0) {
            const int i = waiting[--count], column = i % width, row = i / width;
            const int next[] = {column > 0 ? i - 1 : i, column + 1 < width ? i + 1 : i, row > 0 ? i - width : i,
                row + 1 < height ? i + width : i};
            for (int j = 0; j < 4; j++) {
                if (memcmp(&pixels[next[j]], &old, sizeof(old)) == 0) {
                    pixels[next[j]] = color;
                    waiting[count++] = next[j];
                }
            }
        }
        filled = painting_add(left, top, width, height, pixels);
    }
    free(pixels);
    free(waiting);
    return filled;
}

static double depth_at(const Painting *painting, const double *depths, int column, int row)
{
    const bool inside = column >= 0 && row >= 0 && column < painting->width && row < painting->height;
    return inside ? depths[row * painting->width + column] : -0.5;
}

static void smooth(const Painting *painting, double *depths)
{
    const size_t size = (size_t)painting->width * (size_t)painting->height * sizeof(double);
    double *before = malloc(size);
    if (before == NULL) {
        return; // It is only a little less smooth.
    }
    memcpy(before, depths, size);
    for (int i = 0; i < painting->width * painting->height; i++) {
        double sum = 0;
        for (int j = 0; j < 9; j++) {
            sum += depth_at(painting, before, i % painting->width + j % 3 - 1, i / painting->width + j / 3 - 1);
        }
        depths[i] = painting->pixels[i].a > 0 ? fmax(sum / 9, 0.1) : -0.5;
    }
    free(before);
}

// First the nearest empty pixel above or below, for each pixel. With that, only its own row has to be searched.
static double *measure(const Painting *painting)
{
    const int width = painting->width, height = painting->height;
    double *depths = malloc((size_t)width * (size_t)height * sizeof(double));
    int *steps = malloc((size_t)width * (size_t)height * sizeof(int));
    if (depths == NULL || steps == NULL) {
        free(depths);
        free(steps);
        return NULL;
    }
    for (int i = 0; i < width * height; i++) {
        const int above = i >= width ? steps[i - width] : 0;
        steps[i] = painting->pixels[i].a > 0 ? above + 1 : 0;
    }
    for (int i = width * height - 1; i >= 0; i--) {
        const int below = i + width < width * height ? steps[i + width] : 0;
        steps[i] = below + 1 < steps[i] ? below + 1 : steps[i];
    }
    for (int i = 0; i < width * height; i++) {
        const int column = i % width;
        double nearest = steps[i] - 0.5;
        for (int away = 1; away - 0.5 < nearest; away++) {
            for (int side = -1; side <= 1; side += 2) {
                const int other = column + side * away;
                const int step = other < 0 || other >= width ? 0 : steps[i - column + other];
                nearest = fmin(nearest, hypot(away - 0.5, fmax(step - 0.5, 0)));
            }
        }
        // The edge is in the middle between a pixel and its empty neighbor.
        depths[i] = steps[i] > 0 ? nearest : -0.5;
    }
    free(steps);
    // The steps of a slanted edge would be seen in the light, so every place mixes with those around it.
    for (int i = 0; i < 2; i++) {
        smooth(painting, depths);
    }
    return depths;
}

// All paintings are made here, so this one isn't really const.
static bool has_depths(const Painting *painting)
{
    if (painting->depths == NULL && painting->width > 0) {
        ((Painting *)painting)->depths = measure(painting);
    }
    return painting->depths != NULL;
}

double painting_deepest(const Painting *painting)
{
    double deepest = 0.5;
    if (painting->width * painting->height > 256 * 256 || !has_depths(painting)) {
        return fmin(painting->width, painting->height) / 2.0;
    }
    for (int i = 0; i < painting->width * painting->height; i++) {
        deepest = fmax(deepest, painting->depths[i]);
    }
    return deepest;
}

double painting_depth(const Painting *painting, Point point)
{
    if (!painting_contains(painting, point) || !has_depths(painting)) {
        return 0;
    }
    // Between the middles of four pixels, it goes evenly from one to the next.
    const double x = point.x - painting->left - 0.5, y = point.y - painting->top - 0.5;
    const int column = (int)floor(x), row = (int)floor(y);
    const double right = x - column, down = y - row;
    double depths[4];
    for (int i = 0; i < 4; i++) {
        depths[i] = depth_at(painting, painting->depths, column + i % 2, row + i / 2);
    }
    const double above = depths[0] * (1 - right) + depths[1] * right;
    const double below = depths[2] * (1 - right) + depths[3] * right;
    return fmax(0, above * (1 - down) + below * down);
}
