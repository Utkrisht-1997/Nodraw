// SPDX-License-Identifier: GPL-3.0-or-later
#include "png.h"
#include "read.h"
#include "run.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Far more than 256 nodes need. It stops us from loading a film by mistake.
#define MAX_TEXT_SIZE 1000000

// Returns NULL if the file can't be read. The caller must free the text.
static char *load_text(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    char *text = malloc(MAX_TEXT_SIZE + 1);
    if (text != NULL) {
        const size_t length = fread(text, 1, MAX_TEXT_SIZE, file);
        text[length] = '\0';
        if (ferror(file) || fgetc(file) != EOF) {
            free(text);
            text = NULL;
        }
    }
    fclose(file);
    return text;
}

static bool make_picture(const char *input, const char *text, const char *output)
{
    // Some editors put this invisible mark at the start of a file.
    const char *mark = "\xEF\xBB\xBF";
    if (strncmp(text, mark, strlen(mark)) == 0) {
        text += strlen(mark);
    }

    Graph graph;
    ReadError error;
    if (!graph_read(&graph, text, &error)) {
        fprintf(stderr, "%s, line %d: %s\n", input, error.line, error.message);
        return false;
    }
    if (graph.count == 0 || node_info(graph.nodes[graph.count - 1].kind)->output != VALUE_IMAGE) {
        fprintf(stderr, "%s: the last node must make an image, like Color or Outline\n", input);
        return false;
    }
    Image image;
    if (!graph_run(&graph, graph.count - 1, &image)) {
        fprintf(stderr, "There is not enough memory for this picture\n");
        return false;
    }
    const bool saved = png_save(&image, output);
    if (!saved) {
        fprintf(stderr, "%s can't be saved\n", output);
    }
    image_free(&image);
    return saved;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        printf("Nodraw %s\n", NODRAW_VERSION);
        printf("To make a picture: nodraw sword.txt sword.png\n");
        return argc == 1 ? 0 : 1;
    }
    // Also protects the graph if the two names are mixed up.
    const char *ending = strrchr(argv[2], '.');
    if (ending == NULL || (strcmp(ending, ".png") != 0 && strcmp(ending, ".PNG") != 0)) {
        fprintf(stderr, "The name of the picture must end in .png, not %s\n", argv[2]);
        return 1;
    }
    char *text = load_text(argv[1]);
    if (text == NULL) {
        fprintf(stderr, "%s can't be opened, or it is too big\n", argv[1]);
        return 1;
    }
    const bool made = make_picture(argv[1], text, argv[2]);
    free(text);
    if (made) {
        printf("Saved %s\n", argv[2]);
    }
    return made ? 0 : 1;
}
