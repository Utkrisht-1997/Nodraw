// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_GRAPH_H
#define NODRAW_GRAPH_H

#include <stdbool.h>
#include <stddef.h>

#define GRAPH_MAX_NODES 256
#define NODE_MAX_INPUTS 32
#define NODE_MAX_SETTINGS 4
#define NO_NODE (-1)
#define NODE_NAME_SIZE 32

// What travels along a connection. A type also fits where a later one is needed,
// because the missing steps happen by themselves. Only palettes stand alone.
typedef enum {
    VALUE_PART,
    VALUE_OBJECT,
    VALUE_SHADED,
    VALUE_PALETTE,
    VALUE_IMAGE,
} ValueType;

typedef enum {
    NODE_RECTANGLE,
    NODE_ELLIPSE,
    NODE_POLYGON,
    NODE_BLADE,
    NODE_GUARD,
    NODE_HANDLE,
    NODE_POMMEL,
    NODE_ASSEMBLE,
    NODE_COMBINE,
    NODE_LAYER,
    NODE_MOVE,
    NODE_ROTATE,
    NODE_SCALE,
    NODE_MIRROR,
    NODE_TAPER,
    NODE_MATERIAL,
    NODE_OWN_COLOR,
    NODE_LAYER_PALETTE,
    NODE_SHADE,
    NODE_PALETTE,
    NODE_COLOR,
    NODE_OUTLINE,
    NODE_OUTPUT,
    NODE_KIND_COUNT,
} NodeKind;

// A new node gets the start value. Settings a node doesn't use have no name.
// If there are choices, the value is the number of one, and NULL comes after the last.
typedef struct {
    const char *name;
    double start, min, max;
    const char *const *choices;
    // The value is red * 65536 + green * 256 + blue. -1 means that Nodraw makes the color.
    bool color;
    bool percent;
} SettingInfo;

typedef struct {
    const char *name;
    ValueType output;
    int input_count;
    ValueType inputs[NODE_MAX_INPUTS];
    SettingInfo settings[NODE_MAX_SETTINGS];
} NodeInfo;

typedef enum {
    SIDE_NONE, // Not attached, so the object stays where it is.
    SIDE_ABOVE,
    SIDE_BELOW,
    SIDE_LEFT,
    SIDE_RIGHT,
    SIDE_MIDDLE,
} Side;

// Where an object of Combine sits, seen from the object at another input.
typedef struct {
    Side side;
    int to;
    double distance;
} Attachment;

// Each input holds the index of the node connected to it, or NO_NODE.
typedef struct {
    NodeKind kind;
    int inputs[NODE_MAX_INPUTS];
    double settings[NODE_MAX_SETTINGS];
    bool hidden; // Its eye is closed, so it is not drawn but keeps its place.
    bool hidden_inputs[NODE_MAX_INPUTS]; // The same for each object of Combine, but only there.
    Attachment attached[NODE_MAX_INPUTS]; // Only used by Combine.
    char name[NODE_NAME_SIZE];            // No other node in the graph has the same.
} Node;

typedef struct {
    Node nodes[GRAPH_MAX_NODES];
    int count;
} Graph;

const NodeInfo *node_info(NodeKind kind);

// Returns the new node's index, or NO_NODE if the graph is full. It is named after its kind,
// with a number if there is already such a name.
int graph_add(Graph *graph, NodeKind kind);

// Returns false, changing nothing, if another node has this name or a graph file couldn't have
// it. It needs a letter first and then letters, digits, spaces or _. Capitals don't matter.
bool graph_rename(Graph *graph, int index, const char *name);

// Returns false, changing nothing, if there is no such setting or the value is
// outside its limits.
bool graph_set(Graph *graph, int index, int setting, double value);

// Replaces any earlier connection. Returns false, changing nothing, if the two
// don't fit together or the connection would make a loop.
bool graph_connect(Graph *graph, int from, int to, int input);

// Attaches an object of Combine to another one, or sets it free. Returns false, changing
// nothing, if one of them is missing or it would be attached to itself through others.
bool graph_attach(Graph *graph, int index, int input, Attachment attachment);

// Moves a connection of a node to another of its inputs, with its eye and attachment. Those
// between the two move by one to make room. Returns false, changing nothing, if there is no
// such node or input.
bool graph_move_input(Graph *graph, int index, int from, int to);

// Removes a node. What was connected to its first input takes its place, if that
// fits. All later nodes move down by one, so their index changes.
void graph_remove(Graph *graph, int index);

// Returns the Output node. If there is none, it adds one after the last node.
// Returns NO_NODE if that is not possible, because the last node makes nothing to show.
int graph_output(Graph *graph);

// Tells whether graph_connect would work, without changing anything. If not, reason
// says why in words for the user. It is empty if there is no such node or input.
bool graph_can_connect(const Graph *graph, int from, int to, int input, char *reason, size_t size);

// Fills order with the index of every node, each one after the nodes it needs.
// Returns false if there is a loop.
bool graph_order(const Graph *graph, int order[GRAPH_MAX_NODES]);

#endif
