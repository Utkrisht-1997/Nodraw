// SPDX-License-Identifier: GPL-3.0-or-later
#include "sheet.h"

#include "animation.h"
#include "run.h"

#include <stdarg.h>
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

static int find_foot(const Image *frame, int least)
{
    for (int i = (least + 1) * frame->width; i < frame->width * frame->height; i++) {
        least = frame->pixels[i].a > 0 ? i / frame->width : least;
    }
    return least;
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
            sheet->foot = find_foot(&frame, i == 0 ? 0 : sheet->foot);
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

// Adds text at this place, and returns the place after it. Also counts what doesn't fit.
static int add(char *text, size_t size, int length, const char *format, ...)
{
    const bool room = (size_t)length < size;
    va_list values;
    va_start(values, format);
    length += vsnprintf(room ? text + length : NULL, room ? size - (size_t)length : 0, format, values);
    va_end(values);
    return length;
}

static int add_animation(Timing timing, char *text, size_t size, int length)
{
    char times[64 * 8] = "", frames[64 * 4] = "", weights[64 * 3] = "";
    for (int i = 0, a = 0, b = 0, c = 0; i < timing.frames; i++) {
        const char *comma = i > 0 ? ", " : "";
        a += snprintf(times + a, sizeof(times) - (size_t)a, "%s%.3f", comma, i / timing.speed);
        b += snprintf(frames + b, sizeof(frames) - (size_t)b, "%s%d", comma, i);
        c += snprintf(weights + c, sizeof(weights) - (size_t)c, "%s1", comma);
    }
    return add(text, size, length,
        "[sub_resource type=\"Animation\" id=\"animation\"]\n"
        "resource_name = \"play\"\nlength = %.3f\nloop_mode = %d\n"
        "tracks/0/type = \"value\"\ntracks/0/imported = false\ntracks/0/enabled = true\n"
        "tracks/0/path = NodePath(\".:frame\")\ntracks/0/interp = 1\ntracks/0/loop_wrap = true\n"
        "tracks/0/keys = {\n\"times\": PackedFloat32Array(%s),\n\"transitions\": PackedFloat32Array(%s),\n"
        "\"update\": 1,\n\"values\": [%s]\n}\n\n"
        "[sub_resource type=\"AnimationLibrary\" id=\"library\"]\n"
        "_data = {\n&\"play\": SubResource(\"animation\")\n}\n\n",
        timing.frames / timing.speed, timing.repeats ? 1 : 0, times, weights, frames);
}

int sheet_shades(const Graph *graph)
{
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].kind == NODE_OUTPUT && graph->nodes[i].settings[6] == 1) {
            return FINE_SHADES;
        }
    }
    return PALETTE_SHADES;
}

bool sheet_draw_shades(const Graph *graph, int result, Image *image)
{
    const int shades = sheet_shades(graph);
    bool made = true;
    *image = (Image){0};
    for (int i = 0; made && i < shades; i++) {
        Image one;
        Sheet sheet;
        made = sheet_draw(graph, result, (Drawing)(DRAW_SHADES + i), &one, &sheet)
            && (i > 0 || image_create(image, one.width, one.height * shades));
        if (made) {
            put_frame(image, &one, 0, i * one.height, 1);
        }
        image_free(&one);
    }
    if (!made) {
        image_free(image);
    }
    return made;
}

int sheet_write(const Graph *graph, Sheet sheet, const char *name, char *text, size_t size)
{
    const Timing timing = animation_timing(graph);
    const bool moves = timing.frames > 1;
    int length = add(text, size, 0,
        "[gd_scene format=3]\n\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_color.png\" id=\"color\"]\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_normal.png\" id=\"normal\"]\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_specular.png\" id=\"specular\"]\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_height.png\" id=\"height\"]\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_shades.png\" id=\"shades\"]\n"
        "[ext_resource type=\"Shader\" path=\"" SHEET_SHADER "\" id=\"shader\"]\n"
        "[ext_resource type=\"Script\" path=\"" SHEET_SCRIPT "\" id=\"script\"]\n\n"
        "[sub_resource type=\"CanvasTexture\" id=\"light\"]\n"
        "diffuse_texture = ExtResource(\"color\")\n"
        "normal_texture = ExtResource(\"normal\")\n"
        "specular_texture = ExtResource(\"specular\")\n\n", name, name, name, name, name);
    length = add(text, size, length,
        "[sub_resource type=\"ShaderMaterial\" id=\"material\"]\n"
        "shader = ExtResource(\"shader\")\n"
        "shader_parameter/height_map = ExtResource(\"height\")\n"
        "shader_parameter/shade_map = ExtResource(\"shades\")\n"
        "shader_parameter/own_shades = true\nshader_parameter/glints = false\n"
        "shader_parameter/frames = Vector2i(%d, %d)\n"
        "shader_parameter/shadows = true\nshader_parameter/shades = %d\n\n",
        sheet.columns, sheet.rows, sheet_shades(graph));
    length = moves ? add_animation(timing, text, size, length) : length;
    length = add(text, size, length,
        "[node name=\"%s\" type=\"Sprite2D\"]\ntexture_filter = 1\nmaterial = SubResource(\"material\")\n"
        "texture = SubResource(\"light\")\nhframes = %d\nvframes = %d\n"
        "script = ExtResource(\"script\")\nfoot = %d\n",
        moves ? "Animation" : "Picture", sheet.columns, sheet.rows, sheet.foot);
    return !moves ? length : add(text, size, length,
        "\n[node name=\"AnimationPlayer\" type=\"AnimationPlayer\" parent=\".\"]\n"
        "libraries = {\n&\"\": SubResource(\"library\")\n}\nautoplay = \"play\"\n");
}
