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

static bool is_view(View view, int left, int top, double zoom)
{
    printf("left %d, top %d, zoom %g ", view.left, view.top, view.zoom);
    return view.left == left && view.top == top && view.zoom == zoom;
}

static bool is_camera(Camera camera, double left, double top, double zoom)
{
    printf("left %g, top %g, zoom %g ", camera.left, camera.top, camera.zoom);
    return camera.left == left && camera.top == top && camera.zoom == zoom;
}

int main(void)
{
    // 720 - 48 = 672 pixels are free, and 672 / 32 = 21.
    check(is_view(view_fit(1280, 720, 32, 32), 304, 24, 21), "a wide window is limited by its height");
    check(is_view(view_fit(400, 900, 32, 32), 24, 274, 11), "a tall window is limited by its width");
    check(is_view(view_fit(367, 367, 32, 32), 39, 39, 9), "zoom is rounded down");
    check(is_view(view_fit(1280, 720, 256, 64), 128, 232, 4), "a wide picture fits too");
    check(is_view(view_fit(400, 400, 640, 360), 40, 110, 0.5), "a picture that is too large gets half the size");
    check(is_view(view_fit(400, 400, 200, 1000), 166, 33, 1.0 / 3), "or a third");
    check(view_fit(10, 10, 64, 64).zoom > 0, "a window without any room is harmless");

    // The mouse is over the pixel at 10 before and after: 100 + 10 * 8 = 180, and 80 + 10 * 10 = 180.
    const View view = {100, 50, 8};
    check(is_view(view_zoom(view, 180, 130, 1), 80, 30, 10), "the pixel under the mouse stays when zooming in");
    check(is_view(view_zoom(view, 180, 130, -1), 120, 70, 6), "and when zooming out");
    check(view_zoom((View){0, 0, 1}, 0, 0, -1).zoom == 0.5 && view_zoom((View){0, 0, 0.5}, 0, 0, 1).zoom == 1
            && view_zoom((View){0, 0, 1}, 0, 0, 1).zoom == 2, "around the real size, the zoom has whole steps");
    check(view_zoom((View){0, 0, 128}, 0, 0, 1).zoom == 128, "this zoom has a limit too");
    check(is_view(view_keep_inside((View){-900, 700, 8}, 400, 400, 32, 32), -224, 368, 8),
        "a picture can't be moved out of the window");

    check(is_camera(camera_fit(0, 0, 400, 100, 800, 600), -200, -250, 1), "a small area is not enlarged");
    check(is_camera(camera_fit(0, 0, 1600, 100, 800, 600), 0, -550, 0.5), "a wide area is made smaller");
    check(is_camera(camera_fit(50, 20, 100, 1200, 800, 600), -700, 20, 0.5), "so is a tall one, anywhere");
    check(is_camera(camera_fit(0, 0, 400, 100, 0, 0), 200, 50, 0.1), "a window without any size is harmless");

    // The mouse is over 10 + 100 / 1 = 110, and later over 60 + 100 / 2 = 110.
    const Camera camera = {10, 20, 1};
    check(is_camera(camera_zoom(camera, 100, 40, 2), 60, 40, 2), "the point under the mouse stays when zooming in");
    check(is_camera(camera_zoom(camera, 100, 40, 0.5), -90, -20, 0.5), "and when zooming out");
    check(camera_zoom(camera, 100, 40, 1000).zoom == 4, "zooming in has a limit");
    check(is_camera(camera_zoom((Camera){10, 20, 4}, 100, 40, 2), 10, 20, 4), "at the limit nothing moves");
    return failures == 0 ? 0 : 1;
}
