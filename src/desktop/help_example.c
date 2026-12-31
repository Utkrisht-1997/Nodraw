// SPDX-License-Identifier: GPL-3.0-or-later
#include "help_example.h"

#include "layout.h"
#include "picture.h"
#include "read.h"
#include "run.h"
#include "settings.h"

#include <dcimgui.h>

static Graph graph;
static int count; // 0 if the page has no example.
static int explained, shown;

// What the shown node gives, and what each of its inputs gives. NULL if there is nothing.
static SDL_Texture *result, *inputs[NODE_MAX_INPUTS];

void help_example_clear(void)
{
    drop_texture(result);
    result = NULL;
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        drop_texture(inputs[i]);
        inputs[i] = NULL;
    }
}

// The caller must free it with drop_texture.
static SDL_Texture *make_picture(SDL_Renderer *renderer, int node)
{
    Image image;
    if (node == NO_NODE || node_info(graph.nodes[node].kind)->output == VALUE_AXIS
        || !graph_run_node(&graph, node, &image)) {
        return NULL;
    }
    SDL_Texture *picture = make_texture(renderer, &image);
    image_free(&image);
    return picture;
}

static void make_pictures(SDL_Renderer *renderer)
{
    help_example_clear();
    result = make_picture(renderer, shown);
    for (int i = 0; i < node_info(graph.nodes[shown].kind)->input_count; i++) {
        inputs[i] = make_picture(renderer, graph.nodes[shown].inputs[i]);
    }
}

// Finds the node that the page is about. An Axis has no picture, so the last node, which uses it, is shown instead.
static void start(SDL_Renderer *renderer, const HelpPage *page)
{
    char drawing[4096];
    ReadError error;
    help_example_clear();
    count = 0;
    if (!help_example(page, drawing, sizeof(drawing)) || !graph_read(&graph, drawing, 0, &error)) {
        return;
    }
    count = graph.count;
    for (int i = 0; i < count; i++) {
        explained = SDL_strcmp(node_info(graph.nodes[i].kind)->name, page->title) == 0 ? i : explained;
    }
    shown = graph.nodes[explained].kind == NODE_AXIS ? count - 1 : explained;
    make_pictures(renderer);
}

static void show_picture(SDL_Texture *picture, const char *name)
{
    const float size = ImGui_GetFontSize() * 7;
    ImGui_BeginGroup();
    const ImVec2 place = ImGui_GetCursorScreenPos();
    ImDrawList_AddRectFilled(ImGui_GetWindowDrawList(), place, (ImVec2){place.x + size, place.y + size},
        IM_COL32(92, 92, 92, 255));
    draw_small_picture(picture, place.x, place.y, size, size);
    ImGui_Dummy((ImVec2){size, size});
    ImGui_TextDisabled("%s", name);
    ImGui_EndGroup();
}

void help_example_show(SDL_Renderer *renderer, const HelpPage *page, bool restarts)
{
    if (restarts) {
        start(renderer, page);
    }
    if (count == 0 || result == NULL) {
        return;
    }
    ImGui_SeparatorText("Example");
    // As many next to each other as there is room for.
    const float needed = ImGui_GetFontSize() * 8;
    for (int i = 0; i < NODE_MAX_INPUTS; i++) {
        if (inputs[i] != NULL) {
            show_picture(inputs[i], "goes in");
            ImGui_SameLine();
            if (ImGui_GetContentRegionAvail().x < needed) {
                ImGui_NewLine();
            }
        }
    }
    show_picture(result, "comes out");
    const NodeInfo *info = node_info(graph.nodes[explained].kind);
    bool changed = false;
    for (int i = 0; i < NODE_MAX_SETTINGS && info->settings[i].name != NULL; i++) {
        changed = (!info->settings[i].painting && setting_is_used(&graph.nodes[explained], i)
            && show_setting(&graph, explained, i, false)) || changed;
    }
    if (info->settings[0].name != NULL) {
        ImGui_TextDisabled("Try it here. Your drawing stays as it is.");
    }
    if (changed) {
        make_pictures(renderer);
    }
}
