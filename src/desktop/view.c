// SPDX-License-Identifier: GPL-3.0-or-later
#include "view.h"

#include <stdbool.h>

#define MIN_ZOOM 0.1
#define MAX_ZOOM 4
#define MAX_PICTURE_ZOOM 128

View view_fit(int window_width, int window_height, int picture_width, int picture_height)
{
    const int margin = 24;
    const int width = window_width - 2 * margin > 1 ? window_width - 2 * margin : 1;
    const int height = window_height - 2 * margin > 1 ? window_height - 2 * margin : 1;
    const int across = width / picture_width, down = height / picture_height;
    double zoom = across < down ? across : down;
    if (zoom < 1) {
        const int wider = (picture_width + width - 1) / width, higher = (picture_height + height - 1) / height;
        zoom = 1.0 / (wider > higher ? wider : higher);
    }
    return (View){
        .left = (int)(window_width - picture_width * zoom) / 2,
        .top = (int)(window_height - picture_height * zoom) / 2,
        .zoom = zoom,
    };
}

static int nearest(double number)
{
    return (int)(number < 0 ? number - 0.5 : number + 0.5);
}

View view_zoom(View view, double mouse_x, double mouse_y, int direction)
{
    // Below 1, it is how many times smaller the picture is. That is a whole number too.
    const bool small = view.zoom < 1 || (view.zoom < 2 && direction < 0);
    const int number = (int)((small ? 1 / view.zoom : view.zoom) + 0.5), step = number / 4 > 1 ? number / 4 : 1;
    int next = (direction > 0) == small ? number - step : number + step;
    next = next < 1 ? 1 : next > MAX_PICTURE_ZOOM ? MAX_PICTURE_ZOOM : next;
    const double zoom = small ? 1.0 / next : next;
    return (View){
        .left = nearest(mouse_x - (mouse_x - view.left) * zoom / view.zoom),
        .top = nearest(mouse_y - (mouse_y - view.top) * zoom / view.zoom),
        .zoom = zoom,
    };
}

static int keep_between(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

View view_keep_inside(View view, int window_width, int window_height, int picture_width, int picture_height)
{
    // This much of it can always be seen.
    const int rest = 32;
    view.left = keep_between(view.left, rest - (int)(picture_width * view.zoom), window_width - rest);
    view.top = keep_between(view.top, rest - (int)(picture_height * view.zoom), window_height - rest);
    return view;
}

Camera camera_fit(double left, double top, double width, double height, double window_width, double window_height)
{
    const double across = window_width / width, down = window_height / height;
    double zoom = across < down ? across : down;
    zoom = zoom > 1 ? 1 : zoom < MIN_ZOOM ? MIN_ZOOM : zoom;
    return (Camera){
        .left = left + (width - window_width / zoom) / 2,
        .top = top + (height - window_height / zoom) / 2,
        .zoom = zoom,
    };
}

Camera camera_zoom(Camera camera, double mouse_x, double mouse_y, double factor)
{
    double zoom = camera.zoom * factor;
    zoom = zoom > MAX_ZOOM ? MAX_ZOOM : zoom < MIN_ZOOM ? MIN_ZOOM : zoom;
    return (Camera){
        .left = camera.left + mouse_x / camera.zoom - mouse_x / zoom,
        .top = camera.top + mouse_y / camera.zoom - mouse_y / zoom,
        .zoom = zoom,
    };
}
