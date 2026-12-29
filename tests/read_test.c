// SPDX-License-Identifier: GPL-3.0-or-later
#include "read.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

static void check_error(const char *text, int line, const char *message)
{
    Graph graph;
    ReadError error;
    const bool read = graph_read(&graph, text, &error);
    printf("line %d: %s\n", error.line, error.message);
    check(!read && error.line == line && strcmp(error.message, message) == 0, "the error is clear");
}

int main(void)
{
    Graph graph;
    ReadError error;
    check(graph_read(&graph, "# My sword\nblade = Blade\n\nedge = blade # Again\ncolors = PALETTE", &error),
        "a text can be read");
    check(graph.count == 3, "every line with a name is one node");
    check(graph.nodes[0].kind == NODE_BLADE && graph.nodes[2].kind == NODE_PALETTE, "the kinds are right");
    check(graph.nodes[1].kind == NODE_BLADE, "capitals don't matter");
    check(graph_read(&graph, "", &error) && graph.count == 0, "an empty text gives an empty graph");

    check_error("a = Blade\n= Guard", 2, "a line must start with a name");
    check_error("\nblade Blade", 2, "there must be a = after \"blade\"");
    check_error("blade =\n", 1, "after the = there must be a kind of node, such as Blade");
    check_error("blade = Blde", 1, "there is no kind of node called \"Blde\"");
    check_error("blade = Blades", 1, "there is no kind of node called \"Blades\"");
    check_error("blade = Blad", 1, "there is no kind of node called \"Blad\"");
    check_error("blade = Blade !", 1, "there is something after \"Blade\" that can't be there");

    char many[GRAPH_MAX_NODES * 8 + 16] = "";
    for (int i = 0; i < GRAPH_MAX_NODES; i++) {
        memcpy(many + i * 8, "a=Blade\n", 9);
    }
    check(graph_read(&graph, many, &error) && graph.count == GRAPH_MAX_NODES, "256 nodes can be read");
    memcpy(many + GRAPH_MAX_NODES * 8, "a=Blade", 8);
    check_error(many, 257, "there can't be more than 256 nodes");

    char long_name[400] = "";
    memset(long_name, 'x', sizeof(long_name) - 1);
    check(!graph_read(&graph, long_name, &error) && strlen(error.message) == sizeof(error.message) - 1,
        "a message that is too long is cut off");
    return failures == 0 ? 0 : 1;
}
