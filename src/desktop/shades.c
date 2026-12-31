// SPDX-License-Identifier: GPL-3.0-or-later
#include "shades.h"

#include "part.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

// The settings of a Colorize node after the first one: Color, Darkest, Dark, Brightest and Shine.
#define VALUES 5
#define CUSTOM 2

typedef struct {
    const char *name;
    int values[VALUES];
} Shades;

static const Shades ready[] = {
    {"Steel", {0xA8B8CE, 0x3E4462, 0x707C9C, 0xE8F0F8, 60}},
    {"Gold", {0xE8B240, 0x7A4224, 0xB87428, 0xFFE88C, 60}},
    {"Copper", {0xD0784E, 0x5A2A2E, 0x96493A, 0xF8BC8A, 60}},
    {"Glass", {0x86CEE2, 0x265C8C, 0x4696C0, 0xE0FAFC, 80}},
    {"Stone", {0x928E90, 0x423E4A, 0x68646C, 0xC0BEB8, 0}},
    {"Leather", {0x8A5438, 0x3A2026, 0x60362C, 0xB67A4E, 0}},
    {"Cloth", {0xC83E42, 0x5C1A34, 0x942839, 0xEC7062, 0}},
    {"Bone", {0xDCCCA8, 0x6A5A5A, 0xA8947E, 0xFBF6E0, 0}},
    {"Wood", {0xB6824E, 0x54342A, 0x865836, 0xDEB274, 0}},
    {"Leaf", {0x60A646, 0x1C4A3E, 0x307642, 0xACD662, 10}},
    {"Moss", {0x7C8A3E, 0x2A3A2C, 0x4C5E32, 0xB4BC62, 0}},
    {"Earth", {0x7C5A44, 0x2E2024, 0x523A32, 0xA8835E, 0}},
    {"Sand", {0xE6C383, 0x8A5E46, 0xBE8E5C, 0xFBEBBA, 0}},
    {"Flame", {0xF68A34, 0x8E2323, 0xD2452A, 0xFFE28A, 0}},
    {"Water", {0x4AA3DC, 0x1B3F78, 0x2A6CB0, 0xB2E8F6, 50}},
    {"Ice", {0xBCE2F2, 0x4A6FA8, 0x82B0DA, 0xF6FDFF, 60}},
    {"Snow", {0xE2ECF8, 0x7C8CB8, 0xB0C2E0, 0xFFFFFF, 0}},
    {"Skin", {0xF0B48C, 0x8C4A48, 0xC47E64, 0xFFDEBA, 0}},
    {"Dark skin", {0x94593F, 0x3C2028, 0x663A34, 0xC4855C, 0}},
    {"Slime", {0x80D850, 0x1E5A46, 0x3A9A4A, 0xDCFC9A, 60}},
    {"Ruby", {0xDC3448, 0x54102E, 0x98183C, 0xFF9C94, 70}},
    {"Emerald", {0x38C284, 0x0E4A44, 0x188062, 0xB4F8C0, 70}},
    {"Amethyst", {0xA86CD6, 0x3A1E5E, 0x6A3A9A, 0xE8C2FA, 70}},
    {"Night", {0x384478, 0x12142A, 0x20264A, 0x6478B0, 0}},
};

static bool is_used(const Shades *shades, const Node *node)
{
    bool same = node->settings[0] == CUSTOM;
    for (int i = 0; i < VALUES; i++) {
        same = same && (int)node->settings[1 + i] == shades->values[i];
    }
    return same;
}

static void use(const Shades *shades, Node *node)
{
    node->settings[0] = CUSTOM;
    for (int i = 0; i < VALUES; i++) {
        node->settings[1 + i] = shades->values[i];
    }
}

// Shows the name and the four shades in one row, and returns true if the user clicks on it.
static bool show_row(const Shades *shades, bool used)
{
    const float high = ImGui_GetFrameHeight(), wide = ImGui_GetContentRegionAvail().x;
    ImGui_PushStyleVarImVec2(ImGuiStyleVar_SelectableTextAlign, (ImVec2){0, 0.5f});
    const bool clicked = ImGui_SelectableEx(shades->name, used, 0, (ImVec2){0, high});
    ImGui_PopStyleVar();
    const ImVec2 corner = ImGui_GetItemRectMin();
    const float step = SDL_min(1.4f * high, wide / 8), left = ImGui_GetItemRectMax().x - 4 * step - 4;
    // Dark, bright and the color itself are not in this order in the node.
    static const int places[] = {1, 2, 0, 3};
    const int number = shades->values[0];
    Color made[PALETTE_SHADES];
    color_shades((Color){(Uint8)(number >> 16), (Uint8)(number >> 8), (Uint8)number, 255}, made);
    for (int i = 0; i < PALETTE_SHADES; i++) {
        const int own = shades->values[places[i]];
        const ImU32 color = own < 0 ? IM_COL32(made[i].r, made[i].g, made[i].b, 255)
            : IM_COL32(own >> 16, own >> 8 & 255, own & 255, 255);
        const ImVec2 from = {left + (float)i * step, corner.y + 2};
        ImDrawList_AddRectFilled(ImGui_GetWindowDrawList(), from,
            (ImVec2){from.x + step, corner.y + high - 2}, color);
    }
    return clicked;
}

// Returns the one that the user clicks on, or NULL.
static const Shades *show_list(const Shades *list, int count, const Node *node)
{
    const Shades *taken = NULL;
    for (int i = 0; i < count; i++) {
        ImGui_PushIDInt(i);
        taken = show_row(&list[i], is_used(&list[i], node)) ? &list[i] : taken;
        ImGui_PopID();
    }
    return taken;
}

bool shades_choose(Node *node)
{
    const char *const *choices = node_info(NODE_COLORIZE)->settings[0].choices;
    const char *title = choices[(int)node->settings[0]];
    for (size_t i = 0; i < SDL_arraysize(ready); i++) {
        title = is_used(&ready[i], node) ? ready[i].name : title;
    }
    if (!ImGui_BeginCombo("##palette", title, ImGuiComboFlags_HeightLarge)) {
        return false;
    }
    int choice = -1;
    static const char *const helps[] = {"Every material has its usual colors", "Every material has fiery colors",
        "Your own color", "Your own color, without any light and shadow"};
    for (int i = 0; i < (int)SDL_arraysize(helps); i++) {
        choice = ImGui_SelectableEx(choices[i], choices[i] == title, 0, (ImVec2){0, 0}) ? i : choice;
        ImGui_SetItemTooltip("%s", helps[i]);
    }
    ImGui_SeparatorText("Ready palettes");
    const Shades *taken = show_list(ready, (int)SDL_arraysize(ready), node);
    ImGui_EndCombo();
    if (taken != NULL) {
        use(taken, node);
    } else if (choice >= 0) {
        node->settings[0] = choice;
    }
    return taken != NULL || choice >= 0;
}
