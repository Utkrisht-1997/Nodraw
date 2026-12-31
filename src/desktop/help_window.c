// SPDX-License-Identifier: GPL-3.0-or-later
#include "help_window.h"

#include "help.h"
#include "help_example.h"
#include "windows.h"

#include <dcimgui.h>

static int current;
static char words[64];

// Whether the page begins at its top, and whether the search gets the keyboard.
static bool goes_up, searches;

void help_window_open(const char *title)
{
    const int page = title != NULL ? help_find(title) : -1;
    current = page >= 0 ? page : current;
    goes_up = goes_up || page >= 0;
    words[0] = '\0';
    searches = title == NULL;
    windows_bring(WINDOW_HELP);
}

// Shows the pages that have all of the words. First come those that have them in their name.
static void show_names(const HelpPage *pages, int count, bool typed)
{
    bool found = false;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < count; i++) {
            const bool in_name = help_has_words(&(HelpPage){.title = pages[i].title}, words);
            if (pass == 0 ? !in_name : in_name || !help_has_words(&pages[i], words)) {
                continue;
            }
            if (goes_up && i == current) {
                ImGui_SetScrollHereY(0.5f);
            }
            // While the user types, the best page appears at once.
            if (ImGui_SelectableEx(pages[i].title, i == current, 0, (ImVec2){0, 0}) || (typed && !found)) {
                goes_up = goes_up || current != i;
                current = i;
            }
            found = true;
        }
    }
    if (!found) {
        ImGui_TextWrapped("Nothing has these words. Try fewer, or only the beginning of one.");
    }
}

// Shows the lines of a table, and returns how many these are. The first two are its names and a line.
static int show_table(const char *const *lines, int count)
{
    int columns = -1, used = 0;
    for (const char *letter = lines[0]; *letter != '\0'; letter++) {
        columns += *letter == '|';
    }
    const bool shown = ImGui_BeginTable(lines[0], columns,
        ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp);
    for (int i = 0; shown && i < columns; i++) {
        ImGui_TableSetupColumnEx("", ImGuiTableColumnFlags_WidthStretch, i == columns - 1 ? 3.0f : 1.0f, 0);
    }
    for (; used < count && lines[used][0] == '|'; used++) {
        const char *cell = lines[used] + 1;
        for (int i = 0; shown && used != 1 && i < columns; i++) {
            const char *end = SDL_strchr(cell, '|');
            char text[1024];
            // Each one begins with a space.
            SDL_snprintf(text, sizeof(text), "%.*s", end != NULL ? (int)(end - cell) - 1 : 0, cell + 1);
            ImGui_TableNextColumn();
            if (used == 0) {
                ImGui_TextDisabled("%s", text);
            } else {
                ImGui_TextWrapped("%s", text);
            }
            cell = end != NULL ? end + 1 : cell;
        }
    }
    if (shown) {
        ImGui_EndTable();
    }
    return used;
}

static void show_page(const HelpPage *page)
{
    ImGui_PushFontFloat(NULL, ImGui_GetFontSize() * 1.5f);
    ImGui_TextUnformatted(page->title);
    ImGui_PopFont();
    for (int i = 0; i < page->count && SDL_strcmp(page->lines[i], "```") != 0; i++) {
        if (page->lines[i][0] == '|') {
            i += show_table(&page->lines[i], page->count - i) - 1;
        } else if (page->lines[i][0] == '\0') {
            ImGui_Dummy((ImVec2){0, ImGui_GetFontSize() * 0.3f});
        } else {
            ImGui_TextWrapped("%s", page->lines[i]);
        }
    }
}

void help_window_show(SDL_Renderer *renderer)
{
    const HelpPage *pages;
    const int count = help_pages(&pages);
    if (searches) {
        ImGui_SetKeyboardFocusHere();
        searches = false;
    }
    ImGui_SetNextItemWidth(-1);
    const bool typed = ImGui_InputTextWithHint("##search", "Search", words, sizeof(words), 0);
    if (ImGui_BeginChild("names", (ImVec2){ImGui_GetFontSize() * 11, 0}, 0, 0)) {
        show_names(pages, count, typed && words[0] != '\0');
    }
    ImGui_EndChild();
    ImGui_SameLine();
    const bool is_new = goes_up;
    if (is_new) {
        ImGui_SetNextWindowScroll((ImVec2){0, 0});
        goes_up = false;
    }
    if (ImGui_BeginChild("page", (ImVec2){0, 0}, ImGuiChildFlags_Borders, 0)) {
        show_page(&pages[current]);
        help_example_show(renderer, &pages[current], is_new);
    }
    ImGui_EndChild();
}
