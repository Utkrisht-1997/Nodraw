// SPDX-License-Identifier: GPL-3.0-or-later
#include "sheet.h"

#include "animation.h"
#include "run.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Wider pictures are a problem for some phones.
#define MAX_WIDTH 4096

static void put_frame(Image *image, const Image *frame, int left, int top, int shrink)
{
    for (int i = 0; i < frame->width * frame->height; i++) {
        Color color = frame->pixels[i];
        color.r = (uint8_t)(color.r / shrink);
        color.g = (uint8_t)(color.g / shrink);
        color.b = (uint8_t)(color.b / shrink);
        image_set(image, left + i % frame->width, top + i / frame->width, color);
    }
}

bool sheet_draw(const Graph *graph, int result, Drawing drawing, Image *image, Sheet *sheet)
{
    *image = (Image){0};
    const Timing timing = animation_timing(graph);
    Graph *moment = malloc(sizeof(Graph));
    bool made = moment != NULL;
    for (int i = 0; made && i < timing.frames; i++) {
        memcpy(moment, graph, sizeof(Graph));
        animation_show(moment, timing, i);
        Image frame;
        made = graph_run_as(moment, result, drawing, &frame);
        if (made && i == 0) {
            const int most = MAX_WIDTH / frame.width;
            sheet->columns = timing.frames < most ? timing.frames : most;
            sheet->rows = (timing.frames + sheet->columns - 1) / sheet->columns;
            made = image_create(image, frame.width * sheet->columns, frame.height * sheet->rows);
        }
        if (made) {
            // White means as high as the picture is wide, and the whole picture is wider than a frame.
            put_frame(image, &frame, i % sheet->columns * frame.width, i / sheet->columns * frame.height,
                drawing == DRAW_HEIGHTS ? sheet->columns : 1);
        }
        image_free(&frame);
    }
    free(moment);
    if (!made) {
        image_free(image);
    }
    return made;
}

int sheet_write(const Graph *graph, Sheet sheet, const char *name, char *text, size_t size)
{
    const Timing timing = animation_timing(graph);
    char times[64 * 8] = "", frames[64 * 4] = "", weights[64 * 3] = "";
    for (int i = 0, a = 0, b = 0, c = 0; i < timing.frames; i++) {
        const char *comma = i > 0 ? ", " : "";
        a += snprintf(times + a, sizeof(times) - (size_t)a, "%s%.3f", comma, i / timing.speed);
        b += snprintf(frames + b, sizeof(frames) - (size_t)b, "%s%d", comma, i);
        c += snprintf(weights + c, sizeof(weights) - (size_t)c, "%s1", comma);
    }
    return snprintf(text, size,
        "[gd_scene format=3]\n\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_color.png\" id=\"color\"]\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_normal.png\" id=\"normal\"]\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_specular.png\" id=\"specular\"]\n\n"
        "[sub_resource type=\"CanvasTexture\" id=\"light\"]\n"
        "diffuse_texture = ExtResource(\"color\")\n"
        "normal_texture = ExtResource(\"normal\")\n"
        "specular_texture = ExtResource(\"specular\")\n\n"
        "[sub_resource type=\"Animation\" id=\"animation\"]\n"
        "resource_name = \"play\"\nlength = %.3f\nloop_mode = %d\n"
        "tracks/0/type = \"value\"\ntracks/0/imported = false\ntracks/0/enabled = true\n"
        "tracks/0/path = NodePath(\".:frame\")\ntracks/0/interp = 1\ntracks/0/loop_wrap = true\n"
        "tracks/0/keys = {\n\"times\": PackedFloat32Array(%s),\n\"transitions\": PackedFloat32Array(%s),\n"
        "\"update\": 1,\n\"values\": [%s]\n}\n\n"
        "[sub_resource type=\"AnimationLibrary\" id=\"library\"]\n"
        "_data = {\n&\"play\": SubResource(\"animation\")\n}\n\n"
        "[node name=\"Animation\" type=\"Sprite2D\"]\ntexture_filter = 1\ntexture = SubResource(\"light\")\n"
        "hframes = %d\nvframes = %d\n\n"
        "[node name=\"AnimationPlayer\" type=\"AnimationPlayer\" parent=\".\"]\n"
        "libraries = {\n&\"\": SubResource(\"library\")\n}\nautoplay = \"play\"\n",
        name, name, name, timing.frames / timing.speed, timing.repeats ? 1 : 0, times, weights, frames,
        sheet.columns, sheet.rows);
}
