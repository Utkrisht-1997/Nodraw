// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_EDITOR_H
#define NODRAW_EDITOR_H

#include "layout.h"
#include "view.h"

#include <SDL3/SDL.h>

typedef struct {
    // The small pictures in the nodes, or NULL. They belong to someone else.
    SDL_Texture *const *pictures;
    // The top left corner of every node's box, in the order of the graph.
    Point places[GRAPH_MAX_NODES];
    Camera camera;
    // Where the area with the nodes begins, in the window of Nodraw.
    Point corner;
    // As long as this is true, the camera shows all nodes.
    bool fitted;
    // The Group whose inside is shown, or NO_NODE for everything outside of groups.
    int inside;
    // While this is ticked in there, changes go to the original and its other copies too.
    bool modifies;
    // The node being dragged, or NO_NODE, and where in its box the mouse holds it.
    // When the view is moved, grip is the point that stays under the mouse.
    int dragged;
    bool panning;
    Point grip;
    // The last dragged node is drawn above the others.
    int front;
    // The only selected node, which can be renamed. NO_NODE if there are several or none.
    int selected;
    // All selected nodes. They have a white border, and are moved and deleted together.
    bool chosen[GRAPH_MAX_NODES];
    // While a frame is drawn around nodes, and where it began.
    bool framing;
    Point frame_start;
    // While a new line is drawn: the node it starts from, and the input under the
    // mouse. Both nodes can be NO_NODE.
    int source, target, target_input;
    // If that line was taken off an input: which one. Otherwise moved is NO_NODE.
    int moved, moved_input;
    // While a name in a Combine box is dragged: its row now, and where it started.
    int held_row, first_row;
    // The object of a Combine box whose menu is open, or was the last one.
    int menu_node, menu_row;
    bool menu_opens;
    // Whether any menu or list was open in the frame before.
    bool had_menu;
    // The node whose name is typed right now, or NO_NODE, and what is typed so far.
    int renamed;
    bool rename_starts;
    char typed[NODE_NAME_SIZE];
    // Where the menu for adding a node was opened.
    Point menu;
    // Becomes true when the user wants another drawing as a node there. The answer is editor_add_drawing.
    bool wants_drawing;
    // The box that the user wants to replace with its file, or with another one. Otherwise NO_NODE. The answer is
    // editor_update_drawing.
    int updated;
    bool updates_other;
    // Why the last connection was refused, or empty.
    char reason[160];
    // Anything else the user should know, or empty.
    const char *message;
} Editor;

// Puts all nodes where the file says, or else in columns. The menu shows the saved originals. If there are none,
// every group gets one. Needed whenever the graph is replaced.
void editor_arrange(Editor *editor, Graph *graph, const Graph *saved);

// Tells every node where its box is, so that this can be saved. Returns the originals, which belong to the editor.
const Graph *editor_store_places(const Editor *editor, Graph *graph);

// Goes back to an earlier graph and its originals, which have places. Shows what is inside of this group, or
// everything if it is NO_NODE. If that was shown already, the view stays.
void editor_restore(Editor *editor, const Graph *graph, const Graph *saved, int inside);

// Shows every node as a box, in the current window. The mouse can drag
// and connect them, move the view and zoom. A right
// click adds or deletes a node. A frame selects several. Returns true if the graph changed.
bool show_nodes(Editor *editor, Graph *graph);

// Adds a whole drawing as one box with this name, where the menu was, and puts it into "My nodes". Changes the other
// graph. Returns false if that isn't possible. The user then sees why. File is the name to remember where it came from.
bool editor_add_drawing(Editor *editor, Graph *graph, Graph *other, const char *name, const char *file);

// Replaces what is inside of this box with that drawing, and if all is true, also inside of all others from the same
// file. Their lines, places and names stay. The rest is as in editor_add_drawing.
bool editor_update_drawing(Editor *editor, Graph *graph, Graph *other, int box, const char *file, bool all);

// How many boxes came from the same file.
int editor_count_drawings(const Graph *graph, int box);

// Puts that menu below all boxes that are visible now, for a drawing that doesn't come from the menu.
void editor_find_room(Editor *editor, const Graph *graph);

// Then the Inspector is empty, and the tools for painting go away.
void editor_select_nothing(Editor *editor);

// After a node inside of the open box was changed somewhere else, its original or its copies may have to follow.
void editor_changed(Editor *editor, Graph *graph, int node, const Node *before);

// Remembers how everything is now, before the user can change something.
void editor_watch(const Graph *graph);

// Makes keys for what has changed since then. See animation_record.
bool editor_record(Graph *graph, int frame, bool all);

#endif
