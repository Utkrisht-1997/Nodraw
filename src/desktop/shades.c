// SPDX-License-Identifier: GPL-3.0-or-later
#include "shades.h"

#include "inspector.h"
#include "library.h"
#include "part.h"
#include "settings.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

// What older files have: the color, two dark shades, a light one, and the shine.
#define OLD_VALUES 5

typedef struct {
    const char *name;
    int values[RAMP_SETTINGS]; // In the order of ramp.h.
} Shades;

// Two dark shades and a light one. The places of the others are empty.
#define USUAL 2, 1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1

static const Shades ready[] = {
    {"Steel", {0xA8B8CE, 0x3E4462, 0x707C9C, 0xE8F0F8, 60, USUAL}},
    {"Gold", {0xE8B240, 0x7A4224, 0xB87428, 0xFFE88C, 60, USUAL}},
    {"Copper", {0xD0784E, 0x5A2A2E, 0x96493A, 0xF8BC8A, 60, USUAL}},
    {"Glass", {0x86CEE2, 0x265C8C, 0x4696C0, 0xE0FAFC, 80, USUAL}},
    {"Stone", {0x928E90, 0x423E4A, 0x68646C, 0xC0BEB8, 0, USUAL}},
    {"Leather", {0x8A5438, 0x3A2026, 0x60362C, 0xB67A4E, 0, USUAL}},
    {"Cloth", {0xC83E42, 0x5C1A34, 0x942839, 0xEC7062, 0, USUAL}},
    {"Bone", {0xDCCCA8, 0x6A5A5A, 0xA8947E, 0xFBF6E0, 0, USUAL}},
    {"Wood", {0xB6824E, 0x54342A, 0x865836, 0xDEB274, 0, USUAL}},
    {"Leaf", {0x60A646, 0x1C4A3E, 0x307642, 0xACD662, 10, USUAL}},
    {"Moss", {0x7C8A3E, 0x2A3A2C, 0x4C5E32, 0xB4BC62, 0, USUAL}},
    {"Earth", {0x7C5A44, 0x2E2024, 0x523A32, 0xA8835E, 0, USUAL}},
    {"Sand", {0xE6C383, 0x8A5E46, 0xBE8E5C, 0xFBEBBA, 0, USUAL}},
    {"Flame", {0xF68A34, 0x8E2323, 0xD2452A, 0xFFE28A, 0, USUAL}},
    {"Water", {0x4AA3DC, 0x1B3F78, 0x2A6CB0, 0xB2E8F6, 50, USUAL}},
    {"Ice", {0xBCE2F2, 0x4A6FA8, 0x82B0DA, 0xF6FDFF, 60, USUAL}},
    {"Snow", {0xE2ECF8, 0x7C8CB8, 0xB0C2E0, 0xFFFFFF, 0, USUAL}},
    {"Skin", {0xF0B48C, 0x8C4A48, 0xC47E64, 0xFFDEBA, 0, USUAL}},
    {"Dark skin", {0x94593F, 0x3C2028, 0x663A34, 0xC4855C, 0, USUAL}},
    {"Slime", {0x80D850, 0x1E5A46, 0x3A9A4A, 0xDCFC9A, 60, USUAL}},
    {"Ruby", {0xDC3448, 0x54102E, 0x98183C, 0xFF9C94, 70, USUAL}},
    {"Emerald", {0x38C284, 0x0E4A44, 0x188062, 0xB4F8C0, 70, USUAL}},
    {"Amethyst", {0xA86CD6, 0x3A1E5E, 0x6A3A9A, 0xE8C2FA, 70, USUAL}},
    {"Night", {0x384478, 0x12142A, 0x20264A, 0x6478B0, 0, USUAL}},
};

// Somebody may have changed the file, so every number is checked.
static bool read_values(const char *text, int *values)
{
    const SettingInfo *infos = node_info(NODE_COLORIZE)->settings + COLORIZE_COLORS;
    for (int i = 0; i < RAMP_SETTINGS; i++) {
        char *end;
        const long value = SDL_strtol(text, &end, 10);
        const bool missing = end == text && i >= OLD_VALUES;
        if (!missing && (end == text || value < (long)infos[i].min || value > (long)infos[i].max)) {
            return false;
        }
        values[i] = missing ? (int)infos[i].start : (int)value;
        text = end;
    }
    return true;
}

// Reads those of the user again if something has changed. The names belong to the library.
static const Shades *find_own(int *count)
{
    static Shades *own;
    static int read_count, version = -1;
    const char *const *names = library_names(LIBRARY_PALETTES);
    if (version != library_version()) {
        version = library_version();
        read_count = 0;
        for (int i = 0; names[i] != NULL; i++) {
            Shades *more = SDL_realloc(own, (size_t)(read_count + 1) * sizeof(Shades));
            char *text = more != NULL ? library_load(LIBRARY_PALETTES, names[i]) : NULL;
            own = more != NULL ? more : own;
            Shades one = {names[i], {0}};
            if (text != NULL && read_values(text, one.values)) {
                own[read_count++] = one;
            }
            SDL_free(text);
        }
    }
    *count = read_count;
    return own;
}

static bool is_used(const Shades *shades, const Node *node)
{
    bool same = node->settings[0] == COLORIZE_CUSTOM;
    for (int i = 0; i < RAMP_SETTINGS; i++) {
        same = same && (int)node->settings[COLORIZE_COLORS + i] == shades->values[i];
    }
    return same;
}

static void use(const Shades *shades, Node *node)
{
    node->settings[0] = COLORIZE_CUSTOM;
    for (int i = 0; i < RAMP_SETTINGS; i++) {
        node->settings[COLORIZE_COLORS + i] = shades->values[i];
    }
}

// Shows the name and the shades in one row, and returns true if the user clicks on it.
static bool show_row(const Shades *shades, bool used)
{
    const float high = ImGui_GetFrameHeight(), wide = ImGui_GetContentRegionAvail().x;
    ImGui_PushStyleVarImVec2(ImGuiStyleVar_SelectableTextAlign, (ImVec2){0, 0.5f});
    const bool clicked = ImGui_SelectableEx(shades->name, used, 0, (ImVec2){0, high});
    ImGui_PopStyleVar();
    const ImVec2 corner = ImGui_GetItemRectMin();
    double values[RAMP_SETTINGS];
    for (int i = 0; i < RAMP_SETTINGS; i++) {
        values[i] = shades->values[i];
    }
    const Ramp ramp = ramp_make(values);
    const int count = ramp.darks + 1 + ramp.lights;
    // Many shades become narrower, so that there is room for the name.
    const float step = SDL_min(1.4f * high, wide / 2 / (float)count);
    const float left = ImGui_GetItemRectMax().x - (float)count * step - 4;
    for (int i = 0; i < count; i++) {
        const ImU32 color = IM_COL32(ramp.colors[i].r, ramp.colors[i].g, ramp.colors[i].b, 255);
        const ImVec2 from = {left + (float)i * step, corner.y + 2};
        ImDrawList_AddRectFilled(ImGui_GetWindowDrawList(), from,
            (ImVec2){from.x + step, corner.y + high - 2}, color);
    }
    return clicked;
}

// Returns the one that the user clicks on, or NULL. Node can be NULL. Removed gets the name of one that has to go.
static const Shades *show_list(const Shades *list, int count, const Node *node, const char **removed)
{
    const Shades *taken = NULL;
    for (int i = 0; i < count; i++) {
        ImGui_PushIDInt(i);
        taken = show_row(&list[i], node != NULL && is_used(&list[i], node)) ? &list[i] : taken;
        if (removed != NULL && ImGui_BeginPopupContextItem()) {
            *removed = ImGui_MenuItem("Remove from my palettes") ? list[i].name : *removed;
            ImGui_EndPopup();
        }
        ImGui_PopID();
    }
    return taken;
}

bool shades_choose(Node *node)
{
    const char *const *choices = node_info(NODE_COLORIZE)->settings[0].choices;
    int own_count;
    const Shades *own = find_own(&own_count), *taken = NULL;
    const char *title = choices[(int)node->settings[0]];
    for (size_t i = 0; i < SDL_arraysize(ready); i++) {
        title = is_used(&ready[i], node) ? ready[i].name : title;
    }
    for (int i = 0; i < own_count; i++) {
        title = is_used(&own[i], node) ? own[i].name : title;
    }
    if (!ImGui_BeginCombo("##palette", title, ImGuiComboFlags_HeightLarge)) {
        return false;
    }
    int choice = -1;
    static const char *const helps[] = {"Every material has its usual colors", "Every material has fiery colors",
        "Your own color", "Your own color, without any light and shadow"};
    for (int i = 0; i < (int)SDL_arraysize(helps); i++) {
        // Custom can have a single color too, so this is only for older drawings.
        if (i > COLORIZE_CUSTOM && node->settings[0] != i) {
            continue;
        }
        choice = ImGui_SelectableEx(choices[i], choices[i] == title, 0, (ImVec2){0, 0}) ? i : choice;
        ImGui_SetItemTooltip("%s", helps[i]);
    }
    if (own_count > 0) {
        ImGui_SeparatorText("My palettes");
        ImGui_PushID("own");
        taken = show_list(own, own_count, node, NULL);
        ImGui_PopID();
    }
    ImGui_SeparatorText("Ready palettes");
    const Shades *other = show_list(ready, (int)SDL_arraysize(ready), node, NULL);
    taken = other != NULL ? other : taken;
    ImGui_EndCombo();
    if (taken != NULL) {
        use(taken, node);
    } else if (choice >= 0) {
        node->settings[0] = choice;
    }
    return taken != NULL || choice >= 0;
}

// Lets the user change the shades and keep them. The node in this graph is only for that.
static void show_new(Graph *shelf, const Node *node)
{
    static char name[48];
    show_shades(shelf, 0);
    ImGui_BeginDisabled(node == NULL || node->settings[0] < COLORIZE_CUSTOM);
    if (ImGui_ButtonEx("Take from the selected node", (ImVec2){-1, 0})) {
        double *settings = shelf->nodes[0].settings;
        SDL_memcpy(settings + COLORIZE_COLORS, node->settings + COLORIZE_COLORS, RAMP_SETTINGS * sizeof(double));
        if (node->settings[0] > COLORIZE_CUSTOM) {
            settings[COLORIZE_COLORS + RAMP_DARKS] = settings[COLORIZE_COLORS + RAMP_LIGHTS] = 0;
        }
    }
    ImGui_EndDisabled();
    if (show_keep(name, sizeof(name))) {
        char text[RAMP_SETTINGS * 12] = "";
        for (int i = 0; i < RAMP_SETTINGS; i++) {
            const size_t length = SDL_strlen(text);
            const int value = (int)shelf->nodes[0].settings[COLORIZE_COLORS + i];
            SDL_snprintf(text + length, sizeof(text) - length, "%d\n", value);
        }
        if (library_save(LIBRARY_PALETTES, name, text)) {
            name[0] = '\0';
        }
    }
}

bool shades_show(Graph *graph, int index)
{
    // Too big for the stack on Windows.
    static Graph shelf;
    if (shelf.count == 0) {
        graph_add(&shelf, NODE_COLORIZE);
        double *settings = shelf.nodes[0].settings;
        settings[0] = COLORIZE_CUSTOM;
        settings[COLORIZE_COLORS + RAMP_DARKS] = settings[COLORIZE_COLORS + RAMP_LIGHTS] = 0;
    }
    // The same colors to choose from.
    shelf.color_count = graph->color_count;
    SDL_memcpy(shelf.colors, graph->colors, sizeof(shelf.colors));
    Node *node = index != NO_NODE && graph->nodes[index].kind == NODE_COLORIZE ? &graph->nodes[index] : NULL;
    ImGui_PushStyleColor(ImGuiCol_Text, ImGui_GetColorU32(ImGuiCol_TextDisabled));
    ImGui_TextWrapped(node != NULL ? "Click on one to use it for the selected node."
                                   : "Select a Colorize node, and click on one to use it there.");
    ImGui_PopStyleColor();
    int count;
    const Shades *own = find_own(&count), *taken = NULL;
    const char *removed = NULL;
    ImGui_SeparatorText("My palettes");
    ImGui_PushID("own");
    taken = show_list(own, count, node, &removed);
    ImGui_PopID();
    if (count == 0) {
        ImGui_TextDisabled("None yet");
    }
    if (ImGui_CollapsingHeader("New palette", 0)) {
        show_new(&shelf, node);
    }
    ImGui_SeparatorText("Ready palettes");
    const Shades *other = show_list(ready, (int)SDL_arraysize(ready), node, NULL);
    taken = other != NULL ? other : taken;
    if (taken != NULL) {
        // So a new one can begin with any other.
        use(taken, &shelf.nodes[0]);
    }
    if (taken != NULL && node != NULL) {
        use(taken, node);
    }
    if (removed != NULL) {
        library_remove(LIBRARY_PALETTES, removed);
    }
    return taken != NULL && node != NULL;
}
