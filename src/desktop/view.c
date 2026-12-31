// SPDX-License-Identifier: GPL-3.0-or-later
#include "view.h"

#define MIN_ZOOM 0.1
#define MAX_ZOOM 4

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
