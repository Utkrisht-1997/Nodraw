// SPDX-License-Identifier: GPL-3.0-or-later
#include "animation.h"
#include "panel.h"
#include "read.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static bool is_panel(Panel panel, const int expected[8])
{
    const int found[] = {panel.left, panel.top, panel.width, panel.height, panel.margin_left, panel.margin_top,
        panel.margin_right, panel.margin_bottom};
    return memcmp(found, expected, sizeof(found)) == 0;
}

// Two states of 12 x 10 pixels, with a frame around the middle.
static void check_find(void)
{
    const Color edge = {10, 0, 0, 255}, middle = {200, 0, 0, 255}, corner = {0, 99, 0, 255};
    Image image;
    if (!image_create(&image, 24, 10)) {
        check(false, "there is memory");
        return;
    }
    const Sheet sheet = {2, 1};
    check(is_panel(panel_find(&image, sheet, 2, 12, 10), (int[8]){0}), "an empty picture has no panel");
    for (int i = 0; i < 2 * 9 * 7; i++) {
        const int x = i / 2 % 9, y = i / 2 / 9;
        const bool side = x == 0 || x == 8 || y == 0 || y == 6;
        image_set(&image, i % 2 * 12 + 2 + x, 1 + y, side ? edge : middle);
    }
    check(is_panel(panel_find(&image, sheet, 2, 12, 10), (int[8]){2, 1, 9, 7, 1, 1, 1, 1}),
        "the frame isn't stretched");
    image_set(&image, 12 + 4, 6, corner);
    check(is_panel(panel_find(&image, sheet, 2, 12, 10), (int[8]){2, 1, 9, 7, 3, 1, 1, 2}),
        "what is in only one state counts for all");
    image_free(&image);
}

static void check_write(void)
{
    const Panel panel = {2, 1, 9, 7, 3, 1, 1, 2};
    char text[4096];
    const int one = panel_write(panel, (Sheet){1, 1}, 1, 12, 10, "box.png", text, sizeof(text));
    check(one == (int)strlen(text) && strstr(text, "type=\"StyleBoxTexture\"") != NULL
            && strstr(text, "path=\"box.png\"") != NULL && strstr(text, "margin_left = 3.0") != NULL
            && strstr(text, "Rect2(2, 1, 9, 7)") != NULL, "a panel is a style");
    const int three = panel_write(panel, (Sheet){2, 2}, 3, 12, 10, "box.png", text, sizeof(text));
    check(three == (int)strlen(text) && strstr(text, "type=\"Theme\"") != NULL
            && strstr(text, "Rect2(2, 11, 9, 7)") != NULL && strstr(text, "styles/disabled") != NULL,
        "a button is a theme, also with a state missing");
}

static void check_states(void)
{
    static Graph graph;
    ReadError error;
    check(graph_read(&graph, "r = Rectangle\nkeys r width 1 5 2 9\no = Output r kind Panel frames 9\n", 0, &error),
        "the graph can be read");
    const Timing timing = animation_timing(&graph);
    check(timing.states && timing.frames == 4, "a button has four states at most");
    animation_show(&graph, timing, 1);
    const double second = graph.nodes[0].settings[0];
    animation_show(&graph, timing, 2);
    check(second == 9 && graph.nodes[0].settings[0] == 5, "each state is like the first one, except for its own keys");
}

int main(void)
{
    check_find();
    check_write();
    check_states();
    return failures == 0 ? 0 : 1;
}
