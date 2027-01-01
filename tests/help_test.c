// SPDX-License-Identifier: GPL-3.0-or-later
#include "help.h"
#include "read.h"
#include "run.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

// The first column of a table can have several names, such as "Width, Height".
static bool has_setting(const HelpPage *page, const char *name)
{
    const size_t length = strlen(name);
    for (int i = 0; i < page->count; i++) {
        const char *one = page->lines[i];
        // Every name begins after a line or a comma.
        while (one[0] == (one == page->lines[i] ? '|' : ',')) {
            one += 1 + strspn(one + 1, " ");
            if (strncmp(one, name, length) == 0 && strchr(",|", one[length + strspn(one + length, " ")]) != NULL) {
                return true;
            }
            one += strcspn(one, "|,");
        }
    }
    return false;
}

static void check_page(NodeKind kind)
{
    static Graph graph;
    const NodeInfo *info = node_info(kind);
    const HelpPage *pages;
    help_pages(&pages);
    const int page = help_find(info->name);
    printf("%s: ", info->name);
    check(page >= 0, "it has a page");
    if (page < 0) {
        return;
    }
    for (int i = 0; i < NODE_MAX_SETTINGS && info->settings[i].name != NULL; i++) {
        // All shades have one row together.
        const char *const name = info->settings[i].name;
        const char *const row = strncmp(name, "Dark ", 5) == 0 && name[6] == '\0' ? "Dark 1 to Dark 8"
            : strncmp(name, "Light ", 6) == 0 && name[7] == '\0'                  ? "Light 1 to Light 8"
                                                                                  : name;
        if (!info->settings[i].painting && !has_setting(&pages[page], row)) {
            printf("%s: ", info->settings[i].name);
            check(false, "this setting is explained");
        }
    }
    char drawing[4096];
    ReadError error = {0};
    Image image = {0};
    const bool read = help_example(&pages[page], drawing, sizeof(drawing)) && graph_read(&graph, drawing, 0, &error);
    bool found = false;
    for (int i = 0; read && i < graph.count; i++) {
        found = found || graph.nodes[i].kind == kind;
    }
    int pixels = 0;
    if (found && graph_run_node(&graph, kind == NODE_GROUP ? 0 : graph.count - 1, &image)) {
        for (int i = 0; i < image.width * image.height; i++) {
            pixels += image.pixels[i].a > 0;
        }
    }
    image_free(&image);
    printf("%d pixels, %s: ", pixels, error.message);
    check(pixels > 0, "its example shows it");
}

int main(void)
{
    const HelpPage *pages;
    const int count = help_pages(&pages);
    check(count > NODE_KIND_COUNT && strcmp(pages[0].title, "First steps") == 0, "the document has pages");
    check(help_pages(&pages) == count && pages[0].lines + pages[0].count < pages[1].lines,
        "and each of them has an end");
    for (int i = 0; i < NODE_KIND_COUNT; i++) {
        check_page((NodeKind)i);
    }
    const HelpPage *bend = &pages[help_find("Bend")];
    check(help_has_words(bend, "KNEE elb") && !help_has_words(bend, "knee petals") && help_has_words(bend, ""),
        "a search needs all of its words, in any order");
    check(help_find("Sword") == -1, "other titles have no page");
    return failures == 0 ? 0 : 1;
}
