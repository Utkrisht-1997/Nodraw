// SPDX-License-Identifier: GPL-3.0-or-later
#include "materials.h"

#include "inspector.h"
#include "library.h"
#include "picture.h"
#include "read.h"
#include "run.h"
#include "settings.h"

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
// First the ready ones, then those of the user.
static Look *looks;
static int count;
// Whether taking one changes the surface too.
static bool with_surface = true;
// The one that the user is making.
static Look fresh;

void materials_start(SDL_Renderer *renderer)
{
    painter = renderer;
}

void materials_clear(void)
{
    for (int i = 0; i < count; i++) {
        drop_texture(looks[i].picture);
    }
    drop_texture(fresh.picture);
    fresh.picture = NULL;
    SDL_free(looks);
    looks = NULL;
    count = 0;
}

// Somebody may have changed the file, so every number is checked.
static bool read_settings(const char *text, double *settings)
{
    const SettingInfo *infos = node_info(NODE_MATERIAL)->settings;
    for (int i = 0; i < NODE_MAX_SETTINGS; i++) {
        char *end;
        settings[i] = SDL_strtod(text, &end);
        // A file from before the shades could be added has fewer numbers.
        if (end == text && i == MATERIAL_COLORS + RAMP_DARKS) {
            for (; i < NODE_MAX_SETTINGS; i++) {
                settings[i] = infos[i].start;
            }
            return true;
        }
        const bool whole = infos[i].percent || settings[i] == SDL_floor(settings[i]);
        if (end == text || !whole || !(settings[i] >= infos[i].min && settings[i] <= infos[i].max)) {
            return false;
        }
        text = end;
    }
    return true;
}

// Makes the list again if something has changed. The names belong to the library.
static void update_looks(void)
{
    static int version = -1;
    const char *const *names = library_names(LIBRARY_MATERIALS);
    if (looks != NULL && version == library_version()) {
        return;
    }
    materials_clear();
    version = library_version();
    int most = READY_COUNT;
    while (names[most - READY_COUNT] != NULL) {
        most++;
    }
    looks = SDL_calloc((size_t)most, sizeof(Look));
    for (int i = 0; looks != NULL && i < most; i++) {
        Look *look = &looks[count];
        const bool own = i >= READY_COUNT;
        look->name = own ? names[i - READY_COUNT] : ready[i].name;
        char *text = own ? library_load(LIBRARY_MATERIALS, look->name) : NULL;
        for (int j = 0; !own && j < NODE_MAX_SETTINGS; j++) {
            look->settings[j] = j == 0 ? SDL_min(i + 1, MATERIAL_CUSTOM)
                : j == 1               ? ready[i].surface
                : j == 2               ? ready[i].size
                : j < MATERIAL_COLORS || i < CHOICE_COUNT || j >= MATERIAL_COLORS + RAMP_DARKS
                ? node_info(NODE_MATERIAL)->settings[j].start
                                                          : ready[i].colors[j - MATERIAL_COLORS];
        }
        count += !own || (text != NULL && read_settings(text, look->settings)) ? 1 : 0;
        SDL_free(text);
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
// on, or NULL. Node can be NULL. Removed gets the name of one that has to go, unless it is NULL.
static const Look *show_grid(int from, int to, const Node *node, const char **removed)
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
        if (removed != NULL && ImGui_BeginPopupContextItem()) {
            *removed = ImGui_MenuItem("Remove from my materials") ? looks[i].name : *removed;
            ImGui_EndPopup();
        }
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
    for (int i = CHOICE_COUNT; i < count; i++) {
        title = is_used(&looks[i], node) ? looks[i].name : title;
    }
    if (!ImGui_BeginCombo("##material", title, ImGuiComboFlags_HeightLarge)) {
        return false;
    }
    int choice = -1;
    for (int i = 0; choices[i] != NULL; i++) {
        choice = ImGui_SelectableEx(choices[i], choices[i] == title, 0, (ImVec2){0, 0}) ? i : choice;
    }
    if (count > READY_COUNT) {
        ImGui_SeparatorText("My materials");
    }
    const Look *own = show_rows(READY_COUNT, count, node);
    ImGui_SeparatorText("Ready materials");
    const Look *other = show_rows(CHOICE_COUNT, SDL_min(READY_COUNT, count), node), *taken = own != NULL ? own : other;
    ImGui_EndCombo();
    if (taken != NULL) {
        use(taken, node);
    } else if (choice >= 0) {
        node->settings[0] = choice;
    }
    return taken != NULL || choice >= 0;
}

// Lets the user make a material and keep it. The node in this graph is only for that.
static void show_new(Graph *shelf, const Node *node)
{
    static char name[48];
    double *settings = shelf->nodes[0].settings;
    const float size = 5 * ImGui_GetFontSize();
    if (SDL_memcmp(fresh.settings, settings, sizeof(fresh.settings)) != 0) {
        SDL_memcpy(fresh.settings, settings, sizeof(fresh.settings));
        drop_texture(fresh.picture);
        fresh.picture = NULL;
    }
    const ImVec2 corner = ImGui_GetCursorScreenPos();
    show_ball(&fresh, corner.x + (ImGui_GetContentRegionAvail().x - size) / 2, corner.y, size);
    ImGui_Dummy((ImVec2){size, size});
    show_settings(shelf, 0);
    ImGui_BeginDisabled(node == NULL);
    if (ImGui_ButtonEx("Take from the selected node", (ImVec2){-1, 0})) {
        SDL_memcpy(settings, node->settings, sizeof(node->settings));
    }
    ImGui_EndDisabled();
    if (!show_keep(name, sizeof(name))) {
        return;
    }
    char text[NODE_MAX_SETTINGS * 24] = "";
    for (int i = 0; i < NODE_MAX_SETTINGS; i++) {
        const size_t length = SDL_strlen(text);
        SDL_snprintf(text + length, sizeof(text) - length, "%.10g\n", settings[i]);
    }
    if (library_save(LIBRARY_MATERIALS, name, text)) {
        name[0] = '\0';
    }
}

bool materials_show(Graph *graph, int index)
{
    // Too big for the stack on Windows.
    static Graph shelf;
    if (shelf.count == 0) {
        graph_add(&shelf, NODE_MATERIAL);
        double *settings = shelf.nodes[0].settings;
        settings[0] = MATERIAL_CUSTOM;
        settings[1] = ROUND;
        settings[2] = 8;
        settings[MATERIAL_COLORS + RAMP_DARKS] = settings[MATERIAL_COLORS + RAMP_LIGHTS] = 0;
    }
    // The same colors to choose from.
    shelf.color_count = graph->color_count;
    SDL_memcpy(shelf.colors, graph->colors, sizeof(shelf.colors));
    Node *node = index != NO_NODE && graph->nodes[index].kind == NODE_MATERIAL ? &graph->nodes[index] : NULL;
    update_looks();
    ImGui_PushStyleColor(ImGuiCol_Text, ImGui_GetColorU32(ImGuiCol_TextDisabled));
    ImGui_TextWrapped(node != NULL ? "Click on one to use it for the selected node."
                                   : "Select a Material node, and click on one to use it there.");
    ImGui_PopStyleColor();
    ImGui_Checkbox("With its surface", &with_surface);
    ImGui_SetItemTooltip("Without this, only the colors and the shine change");
    const char *removed = NULL;
    ImGui_SeparatorText("My materials");
    const Look *own = show_grid(READY_COUNT, count, node, &removed);
    if (count <= READY_COUNT) {
        ImGui_TextDisabled("None yet");
    }
    if (ImGui_CollapsingHeader("New material", 0)) {
        show_new(&shelf, node);
    }
    ImGui_SeparatorText("Ready materials");
    const Look *other = show_grid(0, SDL_min(READY_COUNT, count), node, NULL), *taken = own != NULL ? own : other;
    if (taken != NULL) {
        // So a new one can begin with any other.
        use(taken, &shelf.nodes[0]);
    }
    if (taken != NULL && node != NULL) {
        use(taken, node);
    }
    if (removed != NULL) {
        library_remove(LIBRARY_MATERIALS, removed);
    }
    return taken != NULL && node != NULL;
}
