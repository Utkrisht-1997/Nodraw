// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"
#include "run.h"
#include "tileset.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

// A stone ground of 16 pixels, with plain borders of 3 pixels: red, green, blue and white. The last line says which are
// connected. The caller must free the image with image_free.
static Image draw(const char *tileset, Drawing drawing)
{
    static Graph graph;
    char text[1024];
    ReadError error;
    Image image = {0};
    snprintf(text, sizeof(text), "g = Rectangle width 16 height 16\ns = Material g material Stone surface Flat\n"
        "h = Rectangle width 16 height 3\nv = Rectangle width 3 height 16\n"
        "tc = Colorize h palette Plain color 16711680\nt = Move tc down -6.5\n"
        "rc = Colorize v palette Plain color 65280\nr = Move rc right 6.5\n"
        "bc = Colorize h palette Plain color 255\nb = Move bc down 6.5\n"
        "lc = Colorize v palette Plain color 16777215\nl = Move lc right -6.5\n"
        "z = Tileset %s\no = Output z width 16 height 16\n", tileset);
    check(graph_read(&graph, text, 0, &error) && graph_run_as(&graph, graph_output(&graph), drawing, &image),
        "the graph runs");
    return image;
}

static Color find(const Image *image, int mask, int x, int y)
{
    int masks[TILESET_COLUMNS * TILESET_ROWS], tile = 0;
    const int count = tileset_masks(masks);
    while (tile < count - 1 && masks[tile] != mask) {
        tile++;
    }
    return image_get(image, tile % TILESET_COLUMNS * 16 + x, tile / TILESET_COLUMNS * 16 + y);
}

static bool is(Color color, int r, int g, int b)
{
    return color.a == 255 && color.r == r && color.g == g && color.b == b;
}

int main(void)
{
    int masks[TILESET_COLUMNS * TILESET_ROWS];
    check(tileset_masks(masks) == 47 && masks[0] == 0 && masks[46] == 255, "there are 47 tiles");

    Image all = draw("s t r b l corners 0", DRAW_FINISHED);
    check(all.width == 128 && all.height == 96 && image_get(&all, 127, 95).a == 0, "they are in one picture");
    check(is(find(&all, 0, 8, 1), 255, 0, 0) && is(find(&all, 0, 14, 8), 0, 255, 0)
            && is(find(&all, 0, 8, 14), 0, 0, 255)
            && is(find(&all, 0, 1, 8), 255, 255, 255) && is(find(&all, 0, 8, 8), 146, 142, 144),
        "a single tile has every border around its ground");
    check(is(find(&all, 0, 2, 1), 255, 0, 0) && is(find(&all, 0, 1, 2), 255, 255, 255), "two borders share a corner");
    check(is(find(&all, 255, 0, 0), 146, 142, 144), "a tile inside has only ground");
    const int inner = 255 - (1 << NEIGHBOR_TOP_LEFT);
    check(is(find(&all, inner, 1, 2), 255, 0, 0) && is(find(&all, inner, 2, 1), 255, 255, 255)
            && is(find(&all, inner, 3, 3), 146, 142, 144) && is(find(&all, inner, 14, 1), 146, 142, 144),
        "where only a corner is missing, the borders go around it");
    image_free(&all);

    Image round = draw("s t corners 6", DRAW_FINISHED);
    check(find(&round, 0, 0, 0).a == 0 && find(&round, 0, 0, 8).a == 255, "round corners leave the corner empty");
    check(is(find(&round, 0, 14, 8), 255, 0, 0) && is(find(&round, 0, 8, 14), 255, 0, 0)
            && is(find(&round, 0, 1, 8), 255, 0, 0), "a single border is used for every side");
    image_free(&round);

    Image low = draw("s ? ? b corners 0", DRAW_FINISHED);
    check(is(find(&low, 0, 8, 1), 0, 0, 255) && is(find(&low, 0, 1, 8), 0, 0, 255), "it can be any of the four");
    image_free(&low);
    Image none = draw("s", DRAW_FINISHED);
    check(is(find(&none, 0, 0, 8), 146, 142, 144), "without any border, there is only ground");
    image_free(&none);

    static char text[16384];
    const int length = tileset_write("island", 16, 24, text, sizeof(text));
    check(length == (int)strlen(text) && strstr(text, "path=\"island_normal.png\"") != NULL
            && strstr(text, "texture_region_size = Vector2i(16, 24)") != NULL, "Godot finds the pictures");
    check(strstr(text, "\n0:0/0/terrains_peering_bit") == NULL && strstr(text, "\n6:5/0/terrain = 0") != NULL
            && strstr(text, "\n6:5/0/terrains_peering_bit/top_left_corner = 0") != NULL
            && strstr(text, "\n7:5") == NULL,
        "and knows the neighbors of every tile");
    char small[100];
    char map[2048];
    const int written = tileset_write_map("island", 8, map, sizeof(map));
    check(written == (int)strlen(map)
            && strstr(map, "path=\"island_tileset.tres\"") != NULL && strstr(map, "Vector2i(8, 6)") != NULL
            && strstr(map, "/shades = 8\n") != NULL && strstr(map, "\"island_shades.png\"") != NULL,
        "there is a map to paint on");
    check(tileset_write("island", 16, 24, small, sizeof(small)) == length && strlen(small) == sizeof(small) - 1,
        "a text that is too long is cut off");
    return failures == 0 ? 0 : 1;
}
