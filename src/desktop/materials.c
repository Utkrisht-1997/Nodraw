// SPDX-License-Identifier: GPL-3.0-or-later
#include "materials.h"

#include "picture.h"
#include "read.h"
#include "run.h"

#include <dcimgui.h>

// The choices of Surface.
enum { RIDGE = 2, ROUND, BEVEL };

static const struct {
    const char *name;
    int colors[5]; // Color, Darkest, Dark, Brightest and Shine.
    int surface, size;
} ready[] = {
    // The choices of the node, in the same order. They have their own colors.
    {"Steel", {0}, BEVEL, 4},
    {"Gold", {0}, ROUND, 8},
    {"Leather", {0}, ROUND, 6},
    {"Wood", {0}, ROUND, 8},
    {"Stone", {0}, BEVEL, 4},
    {"Glass", {0}, ROUND, 10},
    {"Cloth", {0}, ROUND, 6},
    {"Leaf", {0}, ROUND, 6},
    {"Silver", {0xC4CCD8, 0x4C5068, 0x8890A6, 0xFFFFFF, 80}, BEVEL, 4},
    {"Iron", {0x7C828E, 0x2A2C38, 0x50545F, 0xB4BAC2, 40}, BEVEL, 3},
    {"Rust", {0xA85C38, 0x3E2028, 0x70382C, 0xDC9050, 10}, BEVEL, 3},
    {"Copper", {0xD0784E, 0x5A2A2E, 0x96493A, 0xF8BC8A, 60}, ROUND, 8},
    {"Bronze", {0xB08A44, 0x40302C, 0x745634, 0xE6CC7C, 50}, ROUND, 8},
    {"Blade", {0xB4C4DC, 0x3C4266, 0x74809E, 0xF4FAFF, 80}, RIDGE, 4},
    {"Marble", {0xDCDCE4, 0x74748E, 0xAAAABE, 0xFFFFFF, 40}, ROUND, 6},
    {"Obsidian", {0x3C344E, 0x120E1C, 0x241E32, 0x8C7CB0, 80}, RIDGE, 4},
    {"Clay", {0xC0704C, 0x5C2C30, 0x8E4A3C, 0xE49C70, 0}, ROUND, 8},
    {"Brick", {0xB04E40, 0x4E2030, 0x7E3438, 0xD87A5C, 0}, BEVEL, 2},
    {"Dark wood", {0x744A38, 0x2C1C22, 0x4E302C, 0x9E6E4A, 0}, ROUND, 8},
    {"Bone", {0xDCCCA8, 0x6A5A5A, 0xA8947E, 0xFBF6E0, 0}, ROUND, 6},
    {"Skin", {0xF0B48C, 0x8C4A48, 0xC47E64, 0xFFDEBA, 0}, ROUND, 10},
    {"Dark skin", {0x94593F, 0x3C2028, 0x663A34, 0xC4855C, 0}, ROUND, 10},
    {"Moss", {0x7C8A3E, 0x2A3A2C, 0x4C5E32, 0xB4BC62, 0}, ROUND, 8},
    {"Earth", {0x7C5A44, 0x2E2024, 0x523A32, 0xA8835E, 0}, ROUND, 6},
    {"Sand", {0xE6C383, 0x8A5E46, 0xBE8E5C, 0xFBEBBA, 0}, ROUND, 8},
    {"Snow", {0xE2ECF8, 0x7C8CB8, 0xB0C2E0, 0xFFFFFF, 0}, ROUND, 10},
    {"Ice", {0xBCE2F2, 0x4A6FA8, 0x82B0DA, 0xF6FDFF, 80}, BEVEL, 4},
    {"Water", {0x4AA3DC, 0x1B3F78, 0x2A6CB0, 0xB2E8F6, 60}, ROUND, 10},
    {"Lava", {0xF68A34, 0x8E2323, 0xD2452A, 0xFFE28A, 0}, ROUND, 8},
    {"Slime", {0x80D850, 0x1E5A46, 0x3A9A4A, 0xDCFC9A, 80}, ROUND, 12},
    {"Ruby", {0xDC3448, 0x54102E, 0x98183C, 0xFF9C94, 90}, BEVEL, 5},
    {"Emerald", {0x38C284, 0x0E4A44, 0x188062, 0xB4F8C0, 90}, BEVEL, 5},
};
#define READY_COUNT ((int)SDL_arraysize(ready))
#define CHOICE_COUNT (MATERIAL_CUSTOM - 1)

typedef struct {
    const char *name;
    double settings[NODE_MAX_SETTINGS];
    SDL_Texture *picture; // NULL until it is shown.
} Look;

static SDL_Renderer *painter;
static Look looks[READY_COUNT];
// Whether taking one changes the surface too.
static bool with_surface = true;

void materials_start(SDL_Renderer *renderer)
{
    painter = renderer;
}

void materials_clear(void)
{
    for (int i = 0; i < READY_COUNT; i++) {
        drop_texture(looks[i].picture);
        looks[i].picture = NULL;
    }
}

static void update_looks(void)
{
    for (int i = 0; i < READY_COUNT; i++) {
        Look *look = &looks[i];
        look->name = ready[i].name;
        for (int j = 0; j < NODE_MAX_SETTINGS; j++) {
            look->settings[j] = j == 0 ? SDL_min(i + 1, MATERIAL_CUSTOM)
                : j == 1               ? ready[i].surface
                : j == 2               ? ready[i].size
                : j < MATERIAL_COLORS || i < CHOICE_COUNT ? node_info(NODE_MATERIAL)->settings[j].start
                                                          : ready[i].colors[j - MATERIAL_COLORS];
        }
    }
}

// A ball of this material. The caller must free it with drop_texture.
static SDL_Texture *make_ball(const double *settings)
{
    // Too big for the stack on Windows.
    static Graph graph;
    ReadError error;
    Image image;
    if (graph.count == 0 && !graph_read(&graph, "b = Ellipse width 24 height 24\nm = Material b\n"
            "l = Outline m\no = Output l width 26 height 26\n", 0, &error)) {
        return NULL;
    }
    SDL_memcpy(graph.nodes[1].settings, settings, sizeof(graph.nodes[1].settings));
    if (!graph_run(&graph, graph_output(&graph), &image)) {
        return NULL;
    }
    SDL_Texture *picture = make_texture(painter, &image);
    image_free(&image);
    return picture;
}

static bool is_used(const Look *look, const Node *node)
{
    bool same = true;
    for (int i = 0; i < NODE_MAX_SETTINGS; i++) {
        const bool surface = i > 0 && i < MATERIAL_COLORS;
        same = same && (node->settings[i] == look->settings[i] || (surface && !with_surface));
    }
    return same;
}

static void use(const Look *look, Node *node)
{
    for (int i = 0; i < NODE_MAX_SETTINGS; i++) {
        const bool surface = i > 0 && i < MATERIAL_COLORS;
        node->settings[i] = surface && !with_surface ? node->settings[i] : look->settings[i];
    }
}

static void show_ball(Look *look, float left, float top, float size)
{
    look->picture = look->picture != NULL ? look->picture : make_ball(look->settings);
    draw_small_picture(look->picture, left, top, size, size);
}

// Shows these as balls with their names, as many in a row as there is room for. Returns the one that the user clicks
// on, or NULL. Node can be NULL.
static const Look *show_grid(int from, int to, const Node *node)
{
    const Look *taken = NULL;
    const float text = ImGui_GetFontSize(), size = 3 * text, wide = 4.4f * text, all = ImGui_GetContentRegionAvail().x;
    const int columns = SDL_max((int)(all / wide), 1);
    for (int i = from; i < to; i++) {
        if ((i - from) % columns > 0) {
            ImGui_SameLineEx(0, 0);
        }
        ImGui_PushIDInt(i);
        const bool used = node != NULL && is_used(&looks[i], node);
        taken = ImGui_SelectableEx("##look", used, 0, (ImVec2){all / (float)columns, size + 1.5f * text}) ? &looks[i]
                                                                                                        : taken;
        ImGui_SetItemTooltip("%s", looks[i].name);
        const ImVec2 corner = ImGui_GetItemRectMin(), end = ImGui_GetItemRectMax();
        const float middle = (corner.x + end.x) / 2, name = ImGui_CalcTextSize(looks[i].name).x;
        show_ball(&looks[i], middle - size / 2, corner.y + 2, size);
        ImGui_PushClipRect(corner, end, true);
        ImDrawList_AddText(ImGui_GetWindowDrawList(), (ImVec2){SDL_max(middle - name / 2, corner.x + 2),
            corner.y + size + 4}, ImGui_GetColorU32(ImGuiCol_Text), looks[i].name);
        ImGui_PopClipRect();
        ImGui_PopID();
    }
    return taken;
}

static const Look *show_rows(int from, int to, const Node *node)
{
    const Look *taken = NULL;
    const float high = 1.4f * ImGui_GetFrameHeight();
    for (int i = from; i < to; i++) {
        ImGui_PushIDInt(i);
        ImGui_PushStyleVarImVec2(ImGuiStyleVar_SelectableTextAlign, (ImVec2){0, 0.5f});
        taken = ImGui_SelectableEx(looks[i].name, is_used(&looks[i], node), 0, (ImVec2){0, high}) ? &looks[i] : taken;
        ImGui_PopStyleVar();
        show_ball(&looks[i], ImGui_GetItemRectMax().x - high, ImGui_GetItemRectMin().y, high);
        ImGui_PopID();
    }
    return taken;
}

bool materials_choose(Node *node)
{
    update_looks();
    const char *const *choices = node_info(NODE_MATERIAL)->settings[0].choices;
    const char *title = choices[(int)node->settings[0]];
    for (int i = CHOICE_COUNT; i < READY_COUNT; i++) {
        title = is_used(&looks[i], node) ? looks[i].name : title;
    }
    if (!ImGui_BeginCombo("##material", title, ImGuiComboFlags_HeightLarge)) {
        return false;
    }
    int choice = -1;
    for (int i = 0; choices[i] != NULL; i++) {
        choice = ImGui_SelectableEx(choices[i], choices[i] == title, 0, (ImVec2){0, 0}) ? i : choice;
    }
    ImGui_SeparatorText("Ready materials");
    const Look *taken = show_rows(CHOICE_COUNT, READY_COUNT, node);
    ImGui_EndCombo();
    if (taken != NULL) {
        use(taken, node);
    } else if (choice >= 0) {
        node->settings[0] = choice;
    }
    return taken != NULL || choice >= 0;
}

bool materials_show(Graph *graph, int index)
{
    Node *node = index != NO_NODE && graph->nodes[index].kind == NODE_MATERIAL ? &graph->nodes[index] : NULL;
    update_looks();
    ImGui_PushStyleColor(ImGuiCol_Text, ImGui_GetColorU32(ImGuiCol_TextDisabled));
    ImGui_TextWrapped(node != NULL ? "Click on one to use it for the selected node."
                                   : "Select a Material node, and click on one to use it there.");
    ImGui_PopStyleColor();
    ImGui_Checkbox("With its surface", &with_surface);
    ImGui_SetItemTooltip("Without this, only the colors and the shine change");
    ImGui_Separator();
    const Look *taken = show_grid(0, READY_COUNT, node);
    if (taken != NULL && node != NULL) {
        use(taken, node);
    }
    return taken != NULL && node != NULL;
}
