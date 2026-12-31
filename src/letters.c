// SPDX-License-Identifier: GPL-3.0-or-later
#include "letters.h"

#include <string.h>

// The letters of Nodraw, from ' ' to '~'. A | starts the next row.
static const char *const letters[] = {
    "   ",
    "#|#|#|#|#||#",
    "# #|# #",
    " # #| # #|#####| # #|#####| # #| # #",
    "  #| ####|# #| ###|  # #|####|  #",
    "##  #|##  #|   #|  #| #|#  ##|#  ##",
    " ##|#  #|#  #| ##|# # #|#  #| ## #",
    "#|#",
    " #|#|#|#|#|#| #",
    "#| #| #| #| #| #|#",
    "|# #| #|###| #|# #",
    "||  #|  #|#####|  #|  #",
    "|||||| #| #|#",
    "||||####",
    "||||||#",
    "    #|    #|   #|  #| #|#|#",
    " ###|#   #|#  ##|# # #|##  #|#   #| ###",
    " #|##| #| #| #| #|###",
    " ###|#   #|    #|   #|  #| #|#####",
    " ###|#   #|    #|  ##|    #|#   #| ###",
    "   #|  ##| # #|#  #|#####|   #|   #",
    "#####|#|####|    #|    #|#   #| ###",
    "  ##| #|#|####|#   #|#   #| ###",
    "#####|    #|   #|  #| #| #| #",
    " ###|#   #|#   #| ###|#   #|#   #| ###",
    " ###|#   #|#   #| ####|    #|   #| ##",
    "||#||||#",
    "|| #|||| #|#",
    "   #|  #| #|#| #|  #|   #",
    "|||####||####",
    "#| #|  #|   #|  #| #|#",
    " ###|#   #|    #|   #|  #||  #",
    " ###|#   #|# ###|# # #|# ###|#| ###",
    " ###|#   #|#   #|#####|#   #|#   #|#   #",
    "####|#   #|#   #|####|#   #|#   #|####",
    " ###|#   #|#|#|#|#   #| ###",
    "####|#   #|#   #|#   #|#   #|#   #|####",
    "#####|#|#|####|#|#|#####",
    "#####|#|#|####|#|#|#",
    " ###|#   #|#|#  ##|#   #|#   #| ###",
    "#   #|#   #|#   #|#####|#   #|#   #|#   #",
    "###| #| #| #| #| #|###",
    "    #|    #|    #|    #|    #|#   #| ###",
    "#   #|#  #|# #|##|# #|#  #|#   #",
    "#|#|#|#|#|#|#####",
    "#   #|## ##|# # #|# # #|#   #|#   #|#   #",
    "#   #|##  #|##  #|# # #|#  ##|#  ##|#   #",
    " ###|#   #|#   #|#   #|#   #|#   #| ###",
    "####|#   #|#   #|####|#|#|#",
    " ###|#   #|#   #|#   #|# # #|#  #| ## #",
    "####|#   #|#   #|####|# #|#  #|#   #",
    " ####|#|#| ###|    #|    #|####",
    "#####|  #|  #|  #|  #|  #|  #",
    "#   #|#   #|#   #|#   #|#   #|#   #| ###",
    "#   #|#   #|#   #|#   #|#   #| # #|  #",
    "#   #|#   #|#   #|# # #|# # #|# # #| # #",
    "#   #|#   #| # #|  #| # #|#   #|#   #",
    "#   #|#   #| # #|  #|  #|  #|  #",
    "#####|    #|   #|  #| #|#|#####",
    "##|#|#|#|#|#|##",
    "#|#| #|  #|   #|    #|    #",
    "##| #| #| #| #| #|##",
    " #|# #",
    "|||||||#####",
    "#| #",
    "|| ###|    #| ####|#   #| ####",
    "#|#|####|#   #|#   #|#   #|####",
    "|| ###|#|#|#| ###",
    "    #|    #| ####|#   #|#   #|#   #| ####",
    "|| ###|#   #|#####|#| ###",
    "  ##| #|####| #| #| #| #",
    "|| ####|#   #|#   #|#   #| ####|    #| ###",
    "#|#|####|#   #|#   #|#   #|#   #",
    "#||#|#|#|#|#",
    "  #||  #|  #|  #|  #|  #|# #| #",
    "#|#|#  #|# #|##|# #|#  #",
    "#|#|#|#|#|#| #",
    "|| ## #|# # #|# # #|# # #|# # #",
    "||####|#   #|#   #|#   #|#   #",
    "|| ###|#   #|#   #|#   #| ###",
    "||####|#   #|#   #|#   #|####|#|#",
    "|| ####|#   #|#   #|#   #| ####|    #|    #",
    "||# ##|##|#|#|#",
    "|| ####|#| ###|    #|####",
    " #| #|####| #| #| #|  ##",
    "||#   #|#   #|#   #|#   #| ####",
    "||#   #|#   #|#   #| # #|  #",
    "||#   #|#   #|# # #|# # #| # #",
    "||#   #| # #|  #| # #|#   #",
    "||#   #|#   #|#   #|#   #| ####|    #| ###",
    "||#####|   #|  #| #|#####",
    "  #| #| #|#| #| #|  #",
    "#|#|#|#|#|#|#",
    "#| #| #|  #| #| #|#",
    "||| #  #|# # #|#  #",
};

static const char *find_letter(char letter)
{
    return letter < LETTER_FIRST || letter > LETTER_LAST ? "####|#  #|#  #|#  #|#  #|#  #|####"
                                                       : letters[letter - LETTER_FIRST];
}

int letter_width(char letter)
{
    int most = 0, x = 0;
    for (const char *next = find_letter(letter); *next != '\0'; next++) {
        x = *next == '|' ? 0 : x + 1;
        most = x > most ? x : most;
    }
    return most;
}

bool letter_has_pixel(char letter, int x, int y)
{
    const char *row = find_letter(letter);
    for (; y > 0 && row != NULL; y--) {
        row = strchr(row, '|');
        row = row != NULL ? row + 1 : NULL;
    }
    // A row can be shorter than the letter is wide.
    return y == 0 && row != NULL && x >= 0 && (int)strcspn(row, "|") > x && row[x] == '#';
}

enum { MAX_WIDTH = 6 };

// The sides of the pixels that were already used by an outline. Only the ones at the top, so that every outline is
// found once.
typedef struct {
    char letter;
    bool used[LETTER_HEIGHT + 1][MAX_WIDTH];
} Trace;

// Cuts a hole into a shape, whose outline then goes there and back again.
static void add_hole(Shape *shape, const Shape *hole)
{
    const Point start = shape->points[0];
    shape_add(shape, start);
    // Nothing is between the two, so the surface goes on there.
    shape->joined[shape->count - 1] = true;
    for (int i = 0; i <= hole->count; i++) {
        shape_add(shape, hole->points[i % hole->count]);
    }
    shape->joined[shape->count - 1] = true;
}

// Twice as much as it covers, and less than 0 for a hole.
static double find_area(const Shape *shape)
{
    double area = 0;
    for (int i = 0; i < shape->count; i++) {
        const Point a = shape->points[i], b = shape->points[(i + 1) % shape->count];
        area += a.x * b.y - b.x * a.y;
    }
    return area;
}

// Follows an outline with the pixels on its right, and starts with the top of this one.
static void trace_outline(Trace *trace, int x, int y, double size, Shape *shape)
{
    static const int right[] = {1, 0, -1, 0}, down[] = {0, 1, 0, -1};
    const int start_x = x, start_y = y;
    int side = 0;
    do {
        shape_add(shape, (Point){x * size, y * size});
        // Goes on until the next corner.
        bool turned = false;
        while (!turned) {
            if (side == 0) {
                trace->used[y][x] = true;
            }
            x += right[side];
            y += down[side];
            // The two pixels in front of the corner, on the left and on the right.
            const int a = x + (right[side] - 1 + down[side]) / 2, b = y + (down[side] - 1 - right[side]) / 2;
            const int c = x + (right[side] - 1 - down[side]) / 2, d = y + (down[side] - 1 + right[side]) / 2;
            const bool ahead = letter_has_pixel(trace->letter, c, d);
            const bool left = letter_has_pixel(trace->letter, a, b);
            turned = !ahead || left;
            // Pixels that only touch at a corner belong together, or an x would fall apart.
            side = left ? (side + 3) % 4 : ahead ? side : (side + 1) % 4;
        }
    } while (x != start_x || y != start_y || side != 0);
}

int letter_shapes(char letter, double size, Shape shapes[LETTER_MAX_PARTS])
{
    Trace trace = {.letter = letter};
    int count = 0;
    for (int y = 0; y < LETTER_HEIGHT; y++) {
        for (int x = 0; x < MAX_WIDTH; x++) {
            if (!letter_has_pixel(letter, x, y) || letter_has_pixel(letter, x, y - 1) || trace.used[y][x]) {
                continue;
            }
            Shape shape = {.count = 0};
            trace_outline(&trace, x, y, size, &shape);
            // A hole always comes after the shape around it.
            if (find_area(&shape) < 0 && count > 0) {
                add_hole(&shapes[count - 1], &shape);
            } else if (count < LETTER_MAX_PARTS) {
                shapes[count++] = shape;
            }
        }
    }
    return count;
}
