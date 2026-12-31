// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"
#include "run.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

// A stone with an outline and a shadow on rough ground, moved by this much. The caller must free it with image_free.
static Image draw(const char *kind, int right, int down, Drawing drawing)
{
    static Graph graph;
    char text[1024];
    ReadError error;
    Image image = {0};
    snprintf(text, sizeof(text),
        "g = Rectangle width 24 height 20\nm = Material g material Wood surface Flat\n"
        "n = Noise m amount 60 width 5 height 3\nb = Noise n changes Bumps width 3 height 7\n"
        "e = Ellipse width 14 height 12\nr = Noise e changes Edges amount 80\ns = Shade r shadows 3\nl = Outline s\n"
        "k = Combine b l\nz = Move k right %d down %d\no = Output z width 24 height 20 kind %s\n", right, down, kind);
    check(graph_read(&graph, text, 0, &error) && graph_run_as(&graph, graph_output(&graph), drawing, &image),
        "the graph runs");
    return image;
}

// Tells whether moving everything only moves the pixels, and what leaves on one side comes in at the other.
static bool goes_around(const char *kind, int right, int down)
{
    bool same = true;
    for (int drawing = 0; drawing < DRAWING_COUNT; drawing++) {
        Image a = draw(kind, 0, 0, (Drawing)drawing), b = draw(kind, right, down, (Drawing)drawing);
        for (int i = 0; i < a.width * a.height; i++) {
            const Color before = a.pixels[i];
            const Color after = image_get(&b, (i % a.width + right) % a.width, (i / a.width + down) % a.height);
            same = same && memcmp(&before, &after, sizeof(Color)) == 0;
        }
        image_free(&a);
        image_free(&b);
    }
    return same;
}

int main(void)
{
    check(goes_around("Tile", 9, 0) && goes_around("Tile", 13, 11), "a tile fits to itself on every side");
    check(goes_around("Tile_sideways", 9, 0) && !goes_around("Tile_sideways", 0, 9), "or only on the left and right");
    check(goes_around("Tile_up_and_down", 0, 9) && !goes_around("Tile_up_and_down", 9, 0), "or above and below");
    check(!goes_around("Single_picture", 9, 0), "a single picture doesn't");
    return failures == 0 ? 0 : 1;
}
