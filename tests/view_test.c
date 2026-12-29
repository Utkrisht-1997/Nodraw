// SPDX-License-Identifier: GPL-3.0-or-later
#include "view.h"

#include <stdbool.h>
#include <stdio.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static bool is_view(View view, int left, int top, int zoom)
{
    printf("left %d, top %d, zoom %d ", view.left, view.top, view.zoom);
    return view.left == left && view.top == top && view.zoom == zoom;
}

int main(void)
{
    // 720 - 48 = 672 pixels are free, and 672 / 32 = 21.
    check(is_view(view_fit(1280, 720, 32, 32), 304, 24, 21), "a wide window is limited by its height");
    check(is_view(view_fit(400, 900, 32, 32), 24, 274, 11), "a tall window is limited by its width");
    check(is_view(view_fit(367, 367, 32, 32), 39, 39, 9), "zoom is rounded down");
    check(is_view(view_fit(1280, 720, 256, 64), 128, 232, 4), "a wide picture fits too");
    check(is_view(view_fit(40, 40, 64, 64), -12, -12, 1), "in a tiny window the picture is cut off");
    return failures == 0 ? 0 : 1;
}
