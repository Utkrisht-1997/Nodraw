// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_GRAPH_H
#define NODRAW_GRAPH_H

#include "point.h"
#include "ramp.h"

#include <stdbool.h>
#include <stddef.h>

#define GRAPH_MAX_NODES 1000
#define NODE_MAX_INPUTS 32
#define NODE_MAX_SETTINGS 29
#define NODE_MAX_POINTS 24
#define NODE_MAX_KEYS 48
#define NODE_TEXT_SIZE 64
#define GRAPH_MAX_COLORS 64
// The Kind of Output for a panel or a button, and for all letters in the look of a Text.
#define KIND_PANEL 4
#define KIND_FONT 5
#define NO_NODE (-1)
#define NODE_NAME_SIZE 32

// What travels along a connection. A type also fits where a later one is needed,
// because the missing steps happen by themselves.
typedef enum {
    VALUE_PART,
    VALUE_OBJECT,
    VALUE_IMAGE,
    VALUE_AXIS, // A line that other nodes use. It is never drawn, and always optional.
} ValueType;

typedef enum {
    NODE_RECTANGLE,
    NODE_ELLIPSE,
    NODE_POLYGON,
    NODE_CURVE,
    NODE_TEXT,
    NODE_PAINT,
    NODE_COMBINE,
    NODE_CUT,
    NODE_LAYER,
    NODE_MOVE,
    NODE_CENTER,
    NODE_ROTATE,
    NODE_BEND,
    NODE_ROTATE_3D,
    NODE_SCALE,
    NODE_MIRROR,
    NODE_TAPER,
    NODE_REPEAT,
    NODE_RING,
    NODE_AXIS,
    NODE_MATERIAL,
    NODE_EDGES,
    NODE_NOISE,
    NODE_COLORIZE,
    NODE_GRADIENT,
    NODE_SHADE,
    NODE_OUTLINE,
    NODE_TILESET,
    NODE_OUTPUT,
    NODE_GROUP, // Holds other nodes. It draws nothing itself, and is never connected.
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
    const char *zero; // Shown instead of the number 0, unless it is NULL.
    bool text; // The value is what is written in the node, and not a number.
    bool painting; // The value is the number of a painting.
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
    double shift; // Along that side: to the right or down.
} Attachment;

// A point that the user puts anywhere, seen from the middle of the picture.
typedef struct {
    Point place;
    bool corner; // The curve has a sharp corner here.
} CurvePoint;

// What a copy can have on its own. All before these are settings.
enum { OWN_EYE = NODE_MAX_SETTINGS, OWN_POINTS, OWN_COUNT };

// How a value goes from one key to the next.
typedef enum {
    KEY_SMOOTH, // Starts and stops slowly.
    KEY_EVEN,
    KEY_JUMP, // Stays, and changes at the next key.
} KeyWay;

// Points follow after everything else that can have keys.
enum { KEY_POINT = 100 };

// The value of a setting at one frame of an animation. Float is exact enough, and keeps the nodes small.
typedef struct {
    short setting; // Its number, OWN_EYE, or KEY_POINT and the number of a point.
    short frame;
    short way; // A KeyWay.
    float value, second; // For a point, these are right and down. For an eye, 1 means closed.
} Key;

// What a setting can be in a variation. See variation.h.
typedef struct {
    bool on;
    float from, to; // For a color, all that are between these two.
} Range;

// The choices with their own colors, and the settings where these begin. Their order is that of ramp.h.
enum { MATERIAL_CUSTOM = 9, MATERIAL_COLORS = 7, COLORIZE_CUSTOM = 2, COLORIZE_COLORS = 1 };

// Each input holds the index of the node connected to it, or NO_NODE.
typedef struct {
    NodeKind kind;
    int inputs[NODE_MAX_INPUTS];
    double settings[NODE_MAX_SETTINGS];
    Range ranges[NODE_MAX_SETTINGS];
    CurvePoint points[NODE_MAX_POINTS]; // Only used by Curve, which always has at least two.
    int point_count;
    char text[NODE_TEXT_SIZE]; // For a Text what it shows, and for a Group the file that it came from, or empty.
    Key keys[NODE_MAX_KEYS]; // The settings above are always their values at the frame that is shown.
    int key_count;
    bool hidden; // Its eye is closed, so it is not drawn but keeps its place.
    bool hidden_inputs[NODE_MAX_INPUTS]; // The same for each object of Combine, but only there.
    Attachment attached[NODE_MAX_INPUTS]; // Only used by Combine.
    int group;                            // The Group node that it is inside of, or NO_NODE.
    int result;                           // For a Group: the node inside that gives its result, or NO_NODE.
    int original;                         // What it was copied from, in the graph of originals, or NO_NODE.
    bool own[OWN_COUNT];                  // This differs from the original: a setting, the eye or the points.
    bool shown[NODE_MAX_SETTINGS];        // The Group around it shows this setting too.
    bool open[NODE_MAX_INPUTS];           // For Combine and an axis: stays a dot of its Group without a line.
    char name[NODE_NAME_SIZE];            // No other node in the graph has the same.
    // Where its box is in a file. The editor has its own places, and only uses these to open and save.
    bool placed;
    double x, y;
} Node;

typedef struct {
    Node nodes[GRAPH_MAX_NODES];
    int count;
    int colors[GRAPH_MAX_COLORS]; // The only ones that a finished picture can have. Any, if there are none.
    int color_count;
    bool only_offered; // The colors are only there to choose from, and the picture can have any other too.
} Graph;

const NodeInfo *node_info(NodeKind kind);

// Returns the new node's index, or NO_NODE if the graph is full. It is named after its kind,
// with a number if there is already such a name.
int graph_add(Graph *graph, NodeKind kind);

// Where the colors of this kind begin, or -1 if it has none with shades.
int graph_first_shade(NodeKind kind);

// Adds a shade after the last dark or light one, if there is room, or removes one. -1 is the first dark one, and 1 is
// the first light one. Only for the kinds above.
void graph_add_shade(Node *node, bool light);
void graph_remove_shade(Node *node, int shade);

// The choices of Surface in a shape. Round comes first, because a file from before this setting means that.
enum { SHAPE_ROUND, SHAPE_FLAT };

// The number of that setting, or -1 if this kind doesn't have it.
int graph_shape_surface(NodeKind kind);

// Returns false, changing nothing, if another node of the same group has this name or a graph file couldn't have
// it. It needs a letter first and then letters, digits, spaces or _. Capitals don't matter.
bool graph_rename(Graph *graph, int index, const char *name);

// Capitals don't matter, and a _ is the same as a space.
bool graph_is_same_name(const char *a, const char *b);

// Puts a node into a group, or into none, with this name. It gets a number if the name is taken there.
void graph_put(Graph *graph, int index, int group, const char *name);

// Returns false, changing nothing, if there is no such setting or the value is
// outside its limits.
bool graph_set(Graph *graph, int index, int setting, double value);

// Replaces any earlier connection. Returns false, changing nothing, if the two
// don't fit together or the connection would make a loop.
bool graph_connect(Graph *graph, int from, int to, int input);

// Like graph_connect, but for Combine: a new object is visible, and not attached if the input was
// free. From can be NO_NODE, which takes the line away.
bool graph_set_line(Graph *graph, int from, int to, int input);

// Attaches an object of Combine to another one, or sets it free. Returns false, changing
// nothing, if one of them is missing or it would be attached to itself through others.
bool graph_attach(Graph *graph, int index, int input, Attachment attachment);

// Moves a connection of a node to another of its inputs, with its eye and attachment. Those
// between the two move by one to make room. Returns false, changing nothing, if there is no
// such node or input.
bool graph_move_input(Graph *graph, int index, int from, int to);

// Puts these nodes into a new Group, and returns its index. They stay connected as they are.
// If they don't have exactly one result, or there is an Output, it changes nothing, returns NO_NODE,
// and reason says why.
int graph_group(Graph *graph, const bool chosen[GRAPH_MAX_NODES], char *reason, size_t size);

// Tells whether a node is marked, or inside of one that is.
bool graph_is_marked(const Graph *graph, int index, const bool marked[GRAPH_MAX_NODES]);

// Returns the box that shows a node to someone who looks into this Group, or at everything if it is
// NO_NODE: the node itself or a Group around it. Returns NO_NODE if the node is outside.
int graph_box(const Graph *graph, int index, int group);

// Finds the node and input behind a dot of a Group. Its dots are the free inputs, and those that
// are connected to a node outside. Returns false if it has fewer dots.
bool graph_group_dot(const Graph *graph, int group, int dot, int *node, int *input);

// Returns the node that gives the result of this one: the node itself, or for a Group one inside.
// NO_NODE if the Group is empty.
int graph_result(const Graph *graph, int index);

// Gives a Group the result of this node inside of it. If that would connect nodes in a circle, it
// changes nothing, returns false, and reason says why.
bool graph_use_result(Graph *graph, int index, char *reason, size_t size);

// Copies a node with everything inside of it, in the same order, to the end of another graph.
// Lines from outside are left out. With new names, a copy gets a number if its name is taken.
// Returns the copy, or NO_NODE if there is no room.
int graph_copy(Graph *to, const Graph *from, int index, bool new_names);

// An original can be copied from another one. Returns the first of them, or NO_NODE.
int graph_first_original(const Graph *originals, int original);

// Call this after the user has changed settings or the eye of a node inside of a box. Before is how it
// was. If modify is true, its original and all copies change too, but not what is their own.
void graph_changed(Graph *graph, Graph *originals, int box, int index, const Node *before, bool modify);

// A node with its contents, which are all next to each other.
typedef struct {
    int first;
    int size;
    int root;
} Added;

// After a node was added inside of a box, puts it into its original and all copies too. Returns false,
// changing nothing, if there is no room or a box would be inside of itself. Reason says why.
bool graph_add_to_original(Graph *graph, Graph *originals, Added added, char *reason, size_t size);

// Stands for the result of a Group instead of one of its inputs.
enum { GRAPH_RESULT = -1 };

// After a line inside of a box has changed, or its result with GRAPH_RESULT, the original and all copies
// that had the same get the new one. If the original can't, it returns false, and reason says why.
bool graph_line_changed(Graph *graph, Graph *originals, int box, int node, int input, char *reason, size_t size);

// What the user did with an object of Combine. It is in this row now, and only for ROW_MOVED was it in
// another one before.
typedef struct {
    enum { ROW_EYE, ROW_ATTACHED, ROW_MOVED } kind;
    int row;
    int row_before;
} RowChange;

// The same for a row of Combine. Copies where the row has changed already keep it as it is.
bool graph_row_changed(Graph *graph, Graph *originals, int box, int node, RowChange change, char *reason, size_t size);

// Removes a node. What was connected to its first input takes its place, if that
// fits. What is inside a Group comes out of it. All later nodes move down by one, so their index changes.
void graph_remove(Graph *graph, int index);

// Marks the original of a node inside of this box, and all copies of that. A node that isn't in the
// original marks nothing.
void graph_mark_copies(const Graph *graph, const Graph *originals, int box, int node, bool in_graph[GRAPH_MAX_NODES],
    bool in_originals[GRAPH_MAX_NODES]);

// Shows a setting of a node on the box around it, or hides it there. All copies of the box do the same.
void graph_show_setting(Graph *graph, Graph *originals, int node, int setting, bool shown);

// Connects everything that used this box with another one in the same graph instead. That one also gets its group, its
// eye and then, when the old box is removed, can get its name.
void graph_take_place(Graph *graph, int box, int other);

// Removes a node from the originals like graph_remove. Everything still knows its original after that.
void graph_remove_original(Graph *graph, Graph *originals, int index);

// Returns the Output node. If there is none, it adds one after the last node.
// Returns NO_NODE if the graph is empty.
int graph_output(Graph *graph);

// Tells whether graph_connect would work, without changing anything. If not, reason
// says why in words for the user. It is empty if there is no such node or input.
bool graph_can_connect(const Graph *graph, int from, int to, int input, char *reason, size_t size);

// Fills order with the index of every node, each one after the nodes it needs.
// Returns false if there is a loop.
bool graph_order(const Graph *graph, int order[GRAPH_MAX_NODES]);

#endif
