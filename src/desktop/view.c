// SPDX-License-Identifier: GPL-3.0-or-later
#include "view.h"

View view_fit(int window_width, int window_height, int picture_width, int picture_height)
{
    const int margin = 24;
    const int across = (window_width - 2 * margin) / picture_width;
    const int down = (window_height - 2 * margin) / picture_height;
    int zoom = across < down ? across : down;
    if (zoom < 1) {
        zoom = 1;
    }
    return (View){
        .left = (window_width - picture_width * zoom) / 2,
        .top = (window_height - picture_height * zoom) / 2,
        .zoom = zoom,
    };
}
