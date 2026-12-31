// SPDX-License-Identifier: GPL-3.0-or-later
#include "help.h"

#include "help_text.h"

#include <ctype.h>
#include <string.h>

int help_pages(const HelpPage **pages)
{
    static HelpPage found[HELP_MAX_PAGES];
    static int count;
    const int lines = (int)(sizeof(help_lines) / sizeof(help_lines[0]));
    // Only once, because the text never changes.
    for (int i = count > 0 ? lines : 0; i < lines; i++) {
        if (strncmp(help_lines[i], "## ", 3) == 0 && count < HELP_MAX_PAGES) {
            found[count++] = (HelpPage){help_lines[i] + 3, &help_lines[i + 1], 0};
        } else if (count > 0) {
            found[count - 1].count++;
        }
    }
    *pages = found;
    return count;
}

int help_find(const char *title)
{
    const HelpPage *pages;
    const int count = help_pages(&pages);
    for (int i = 0; i < count; i++) {
        if (strcmp(pages[i].title, title) == 0) {
            return i;
        }
    }
    return -1;
}

static bool has_word(const char *text, const char *word, size_t length)
{
    for (; *text != '\0'; text++) {
        size_t same = 0;
        while (same < length && tolower((unsigned char)text[same]) == tolower((unsigned char)word[same])) {
            same++;
        }
        if (same == length) {
            return true;
        }
    }
    return false;
}

static bool is_fence(const char *line)
{
    return strcmp(line, "```") == 0;
}

bool help_has_words(const HelpPage *page, const char *words)
{
    while (*words != '\0') {
        const size_t length = strcspn(words, " ");
        bool found = length == 0 || has_word(page->title, words, length);
        // Not in the example, because the names in there say nothing.
        for (int i = 0; !found && i < page->count && !is_fence(page->lines[i]); i++) {
            found = has_word(page->lines[i], words, length);
        }
        if (!found) {
            return false;
        }
        words += length + strspn(words + length, " ");
    }
    return true;
}

bool help_example(const HelpPage *page, char *drawing, size_t size)
{
    int line = 0;
    while (line < page->count && !is_fence(page->lines[line])) {
        line++;
    }
    size_t used = 0;
    for (line++; line < page->count && !is_fence(page->lines[line]); line++) {
        const size_t length = strlen(page->lines[line]);
        if (used + length + 2 > size) {
            return false;
        }
        memcpy(drawing + used, page->lines[line], length);
        used += length;
        drawing[used++] = '\n';
    }
    drawing[used] = '\0';
    return used > 0;
}
