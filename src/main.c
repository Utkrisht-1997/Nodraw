// SPDX-License-Identifier: GPL-3.0-or-later
#include "png.h"
#include "read.h"
#include "run.h"
#include "variation.h"
#include "token.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Far more than all nodes need. It stops us from loading a film by mistake.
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

static bool read_seed(const char *text, uint32_t *seed)
{
    Reader reader = {text, 1};
    const Token token = token_read(&reader);
    if (token.kind != TOKEN_NUMBER || *reader.next != '\0' || token.number < 0 || token.number > UINT32_MAX) {
        return false;
    }
    *seed = (uint32_t)token.number;
    return *seed == token.number;
}

static bool make_picture(const char *input, const char *text, uint32_t seed, const char *output)
{
    // Some editors put this invisible mark at the start of a file.
    const char *mark = "\xEF\xBB\xBF";
    if (strncmp(text, mark, strlen(mark)) == 0) {
        text += strlen(mark);
    }

    Graph graph;
    ReadError error;
    if (!graph_read(&graph, text, seed, &error)) {
        fprintf(stderr, "%s, line %d: %s\n", input, error.line, error.message);
        return false;
    }
    if (seed != 0) {
        variation_apply(&graph, seed);
    }
    const int result = graph_output(&graph);
    if (result == NO_NODE) {
        fprintf(stderr, "%s: there must be an Output, or a last node that makes an image, like Color\n", input);
        return false;
    }
    Image image;
    if (!graph_run(&graph, result, &image)) {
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
    if (argc != 3 && argc != 4) {
        printf("Nodraw %s\n", NODRAW_VERSION);
        printf("To make a picture: nodraw sword.txt sword.png\n");
        printf("To choose a seed:  nodraw sword.txt sword.png 7\n");
        return argc == 1 ? 0 : 1;
    }
    // Also protects the graph if the two names are mixed up.
    const char *ending = strrchr(argv[2], '.');
    if (ending == NULL || (strcmp(ending, ".png") != 0 && strcmp(ending, ".PNG") != 0)) {
        fprintf(stderr, "The name of the picture must end in .png, not %s\n", argv[2]);
        return 1;
    }
    uint32_t seed = 0;
    if (argc == 4 && !read_seed(argv[3], &seed)) {
        fprintf(stderr, "The seed must be a whole number, such as 7, not %s\n", argv[3]);
        return 1;
    }
    char *text = load_text(argv[1]);
    if (text == NULL) {
        fprintf(stderr, "%s can't be opened, or it is too big\n", argv[1]);
        return 1;
    }
    const bool made = make_picture(argv[1], text, seed, argv[2]);
    free(text);
    if (made) {
        printf("Saved %s\n", argv[2]);
    }
    return made ? 0 : 1;
}
