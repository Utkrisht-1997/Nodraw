// SPDX-License-Identifier: GPL-3.0-or-later
#include "editor.h"

#include "animation.h"
#include "help_window.h"
#include "number.h"
#include "picture.h"
#include "run.h"
#include "settings.h"
#include "surface.h"
#include "variation.h"

#include <SDL3/SDL.h>
#include <dcimgui.h>

#define RGB(red, green, blue) (0xFF000000u | (ImU32)(blue) << 16 | (ImU32)(green) << 8 | (ImU32)(red))

// Only dots of the same colour can be connected.
static const ImU32 type_colors[] = {
    [VALUE_PART] = RGB(110, 190, 120),
    [VALUE_OBJECT] = RGB(110, 190, 120),
    [VALUE_IMAGE] = RGB(90, 170, 240),
    [VALUE_AXIS] = RGB(240, 170, 80),
};

// The middle of an eye, from the left of its box.
#define EYE_LEFT (BOX_WIDTH - 24)

static const char *input_name(NodeKind kind, int input)
{
    static const char *const types[] = {"Object", "Object", "Image", "Axis"};
    if (kind == NODE_CUT && input == 1) {
        return "Cutter";
    }
    static const char *const pieces[] = {"Ground", "Top", "Right", "Bottom", "Left"};
    return kind == NODE_TILESET ? pieces[input] : types[node_info(kind)->inputs[input]];
}

// Here and below, u is how many pixels of the screen one unit is.
static void show_dot(ImDrawList *list, ImVec2 place, float u, ValueType type)
{
    ImDrawList_AddCircleFilled(list, place, 5 * u, type_colors[type], 0);
}

// Whole pixels keep the borders of boxes sharp.
static ImVec2 on_screen(const Editor *editor, Point place, float u)
{
    return (ImVec2){
        SDL_roundf((float)editor->corner.x + (float)(place.x - editor->camera.left) * u),
        SDL_roundf((float)editor->corner.y + (float)(place.y - editor->camera.top) * u),
    };
}

// Every node the user has made, as it was then, to add it again. They stay here because a graph
// is too big for the stack on Windows.
static struct {
    Graph graph;
    Point places[GRAPH_MAX_NODES];
} originals;

static ImVec2 box_corner(const Editor *editor, int index, float u)
{
    return on_screen(editor, editor->places[index], u);
}

static ImVec2 output_dot(ImVec2 corner, float u)
{
    return (ImVec2){SDL_roundf(corner.x + BOX_WIDTH * u), corner.y + TITLE_HEIGHT * u / 2};
}

static ImVec2 input_dot(ImVec2 corner, int input, float u)
{
    return (ImVec2){corner.x, SDL_roundf(corner.y + TITLE_HEIGHT * u) + (input * ROW_HEIGHT + 5 + ROW_HEIGHT / 2) * u};
}

static ImVec2 input_place(const Editor *editor, const Graph *graph, int node, int input, float u)
{
    const int box = graph_box(graph, node, editor->inside);
    int dot = box == node ? input : 0, inner, inner_input;
    while (box != node && graph_group_dot(graph, box, dot, &inner, &inner_input)
        && (inner != node || inner_input != input)) {
        dot++;
    }
    return input_dot(box_corner(editor, box, u), dot, u);
}

// Where the result of a node is on the screen. If it is outside, its line comes from the left of this input.
static ImVec2 output_place(const Editor *editor, const Graph *graph, int node, int user, int input, float u)
{
    const int box = graph_box(graph, node, editor->inside);
    if (box != NO_NODE) {
        return output_dot(box_corner(editor, box, u), u);
    }
    const ImVec2 dot = input_place(editor, graph, user, input, u);
    return (ImVec2){dot.x - 26 * u, dot.y};
}

static void show_line(ImDrawList *list, ImVec2 from, ImVec2 to, float u, ImU32 color, bool highlighted)
{
    // The line leaves to the right and arrives from the left, even if it must go back.
    const float bend = SDL_max(30 * u, SDL_fabsf(to.x - from.x) / 2);
    ImDrawList_AddBezierCubic(list, from, (ImVec2){from.x + bend, from.y}, (ImVec2){to.x - bend, to.y}, to,
        color, (highlighted ? 4 : 2) * u, 0, 0);
}

// The lines of the highlighted node are thicker.
static void show_lines(ImDrawList *list, const Editor *editor, const Graph *graph, float u, int highlighted)
{
    for (int i = 0; i < graph->count; i++) {
        for (int j = 0; j < NODE_MAX_INPUTS; j++) {
            const int source = graph->nodes[i].inputs[j];
            const bool taken_off = editor->source != NO_NODE && i == editor->moved && j == editor->moved_input;
            const int box = graph_box(graph, i, editor->inside);
            const int from = source == NO_NODE ? NO_NODE : graph_box(graph, source, editor->inside);
            if (source != NO_NODE && !taken_off && box != NO_NODE && box != from) {
                show_line(list, output_place(editor, graph, source, i, j, u), input_place(editor, graph, i, j, u), u,
                    type_colors[node_info(graph->nodes[source].kind)->output],
                    highlighted != NO_NODE && (box == highlighted || from == highlighted));
            }
        }
    }
}

// Shows text that ends before the eye, or before the triangle in a Combine box.
static void show_name(ImDrawList *list, ImVec2 corner, ImVec2 place, float width, ImU32 color, const char *text)
{
    ImDrawList_PushClipRect(list, corner, (ImVec2){corner.x + width, corner.y + 10000}, true);
    ImDrawList_AddText(list, place, color, text);
    ImDrawList_PopClipRect(list);
}

// What the user sees of a node: its name, or the one of the closed box that it is in.
static const char *visible_name(const Graph *graph, int index, int inside)
{
    while (graph_box(graph, index, inside) == NO_NODE) {
        inside = graph->nodes[inside].group;
    }
    return graph->nodes[graph_box(graph, index, inside)].name;
}

// Inside of a group: names what comes from outside, and marks what gives the result.
static void show_ends(ImDrawList *list, const Editor *editor, const Graph *graph, float u)
{
    const ImU32 color = RGB(140, 155, 190);
    for (int i = 0; i < graph->count * NODE_MAX_INPUTS; i++) {
        const int node = i / NODE_MAX_INPUTS, input = i % NODE_MAX_INPUTS, source = graph->nodes[node].inputs[input];
        if (source != NO_NODE && graph_box(graph, node, editor->inside) != NO_NODE
            && graph_box(graph, source, editor->inside) == NO_NODE) {
            const ImVec2 end = output_place(editor, graph, source, node, input, u);
            const char *name = visible_name(graph, source, editor->inside);
            const float left = end.x - 5 * u - ImGui_CalcTextSize(name).x;
            ImDrawList_AddText(list, (ImVec2){left, end.y - 8 * u}, color, name);
        }
    }
    const int result = graph_result(graph, editor->inside);
    if (result != NO_NODE) {
        const ImVec2 dot = output_place(editor, graph, result, NO_NODE, 0, u), end = {dot.x + 26 * u, dot.y};
        show_line(list, dot, end, u, type_colors[VALUE_OBJECT], false);
        ImDrawList_AddText(list, (ImVec2){end.x + 5 * u, end.y - ImGui_GetFontSize() / 2}, color, "Result");
    }
}

static void show_small_picture(ImDrawList *list, const Editor *editor, const Graph *graph, int index, float u)
{
    Point place;
    if (!find_picture_place(graph, index, &place)) {
        return;
    }
    const ImVec2 corner = box_corner(editor, index, u);
    const ImVec2 from = {corner.x + (float)place.x * u, corner.y + (float)place.y * u};
    const ImVec2 to = {from.x + PICTURE_SIZE * u, from.y + PICTURE_SIZE * u};
    // Light enough to see black on it.
    ImDrawList_AddRectFilledEx(list, from, to, RGB(76, 76, 90), 4 * u, 0);
    const int result = graph_result(graph, index);
    SDL_Texture *picture = result == NO_NODE ? NULL : editor->pictures[result];
    if (picture != NULL) {
        draw_small_picture(picture, from.x, from.y, PICTURE_SIZE * u, PICTURE_SIZE * u);
    }
}

static void show_box(ImDrawList *list, const Editor *editor, const Graph *graph, int index, float u, ImU32 border)
{
    const ImVec2 corner = box_corner(editor, index, u);
    const Node *node = &graph->nodes[index];
    const NodeKind kind = node->kind;
    const NodeInfo *info = node_info(kind);
    const float x = corner.x, y = corner.y, round = 6 * u, text_top = 6 * u;
    const float right = SDL_roundf(x + BOX_WIDTH * u), title_bottom = SDL_roundf(y + TITLE_HEIGHT * u);
    const float bottom = SDL_roundf(y + (float)find_height(graph, index) * u);

    ImDrawList_AddRectFilledEx(list, corner, (ImVec2){right, bottom}, RGB(41, 41, 51), round, 0);
    ImDrawList_AddRectFilledEx(list, corner, (ImVec2){right, title_bottom}, RGB(58, 74, 110), round,
        ImDrawFlags_RoundCornersTop);
    ImDrawList_AddRectEx(list, corner, (ImVec2){right, bottom}, border, round, 1, 0);
    show_name(list, corner, (ImVec2){x + 10 * u, y + text_top}, (EYE_LEFT - 12) * u, RGB(240, 240, 245), node->name);
    // The kind of node follows, unless its name already says it, such as "Ellipse 2".
    const size_t length = SDL_strlen(info->name);
    if (SDL_strncmp(node->name, info->name, length) != 0 || (node->name[length] != '\0' && node->name[length] != ' ')) {
        const float end = x + 17 * u + ImGui_CalcTextSize(node->name).x;
        show_name(list, corner, (ImVec2){end, y + text_top}, (EYE_LEFT - 12) * u, RGB(140, 155, 190), info->name);
    }
    show_small_picture(list, editor, graph, index, u);
    if (kind != NODE_OUTPUT) {
        show_dot(list, output_dot(corner, u), u, info->output);
    }

    for (int i = 0; i < count_dots(graph, index); i++) {
        const float top = title_bottom + (i * ROW_HEIGHT + 5) * u;
        int inner = index, input = i;
        const bool behind = kind == NODE_GROUP && graph_group_dot(graph, index, i, &inner, &input);
        const Node *owner = &graph->nodes[inner];
        // Many objects can be connected to Combine, so their names say more.
        const bool named = owner->kind == NODE_COMBINE && owner->inputs[input] != NO_NODE;
        // Most single inputs are called Object, so the name of the node inside says more.
        const char *name = named ? visible_name(graph, owner->inputs[input], editor->inside)
            : behind && node_info(owner->kind)->input_count == 1 ? owner->name
                                                                 : input_name(owner->kind, input);
        show_name(list, corner, (ImVec2){x + 12 * u, top + 4 * u}, (named ? EYE_LEFT - 24 : BOX_WIDTH) * u,
            RGB(200, 200, 210), name);
        show_dot(list, input_dot(corner, i, u), u, node_info(owner->kind)->inputs[input]);
    }
}

// The eye decides whether the picture shows something. Returns true if it was clicked.
static bool show_eye(bool *hidden, ImVec2 middle, float u)
{
    ImGui_SetCursorScreenPos((ImVec2){middle.x - 10 * u, middle.y - 9 * u});
    const bool clicked = ImGui_InvisibleButton("eye", (ImVec2){20 * u, 18 * u}, 0);
    ImGui_SetItemTooltip("%s", *hidden ? "Show" : "Hide");
    *hidden = *hidden != clicked;

    ImDrawList *list = ImGui_GetWindowDrawList();
    const ImU32 usual = *hidden ? RGB(130, 140, 165) : RGB(200, 210, 230);
    const ImU32 color = ImGui_IsItemHovered(0) ? RGB(255, 255, 255) : usual;
    const ImVec2 left = {middle.x - 7 * u, middle.y}, right = {middle.x + 7 * u, middle.y};
    ImDrawList_AddBezierQuadratic(list, left, (ImVec2){middle.x, middle.y + 8 * u}, right, color, 1.5f * u, 0, 0);
    if (!*hidden) {
        ImDrawList_AddBezierQuadratic(list, left, (ImVec2){middle.x, middle.y - 8 * u}, right, color, 1.5f * u, 0, 0);
        ImDrawList_AddCircleFilled(list, middle, 2 * u, color, 0);
        return clicked;
    }
    for (int i = -1; i <= 1; i++) {
        const ImVec2 lash = {middle.x + 4 * i * u, middle.y + (i == 0 ? 4 : 3) * u};
        ImDrawList_AddLineEx(list, lash, (ImVec2){lash.x + 1.5f * i * u, lash.y + 3 * u}, color, 1.5f * u, 0);
    }
    return clicked;
}

// A small triangle shows on which side of another object this one is. A dot means on its middle.
static void show_side(ImDrawList *list, Side side, ImVec2 middle, float u)
{
    static const ImVec2 directions[] = {[SIDE_ABOVE] = {0, -1}, [SIDE_BELOW] = {0, 1}, [SIDE_LEFT] = {-1, 0},
        [SIDE_RIGHT] = {1, 0}, [SIDE_MIDDLE] = {0, 0}};
    const ImU32 color = RGB(150, 200, 255);
    if (side == SIDE_MIDDLE) {
        ImDrawList_AddCircleFilled(list, middle, 3 * u, color, 0);
        return;
    }
    const float x = directions[side].x * 4 * u, y = directions[side].y * 4 * u;
    ImDrawList_AddTriangleFilled(list, (ImVec2){middle.x + x, middle.y + y},
        (ImVec2){middle.x - x - y, middle.y - y + x}, (ImVec2){middle.x - x + y, middle.y - y - x}, color);
}

// Lights up a name in a Combine box.
static void show_row(ImDrawList *list, ImVec2 corner, int row, float u, ImU32 color)
{
    const float top = corner.y + (TITLE_HEIGHT + 5 + (float)row * ROW_HEIGHT) * u;
    ImDrawList_AddRectFilledEx(list, (ImVec2){corner.x + 8 * u, top},
        (ImVec2){corner.x + (BOX_WIDTH - 6) * u, top + ROW_HEIGHT * u}, color, 4 * u, 0);
}

// With the tick, what was done to a row of Combine goes to the original too.
static void row_changed(Editor *editor, Graph *graph, int node, RowChange change)
{
    if (editor->inside != NO_NODE && editor->modifies) {
        graph_row_changed(graph, &originals.graph, editor->inside, node, change, editor->reason,
            sizeof(editor->reason));
    }
}

// Shows the eyes in a Combine box, and lets the user drag its names up and down.
// Returns true if anything changed.
static bool show_objects(Editor *editor, Graph *graph, int index, ImVec2 corner, float u)
{
    Node *node = &graph->nodes[index];
    int last = dot_count(node) - 1;
    while (last >= 0 && node->inputs[last] == NO_NODE) {
        last--;
    }
    const float top = corner.y + (TITLE_HEIGHT + 5) * u, height = ROW_HEIGHT * u;
    bool changed = false;
    for (int i = 0; i <= last; i++) {
        if (node->inputs[i] == NO_NODE) {
            continue;
        }
        ImGui_PushIDInt(i);
        const ImVec2 eye = {corner.x + EYE_LEFT * u, top + ((float)i + 0.5f) * height};
        if (show_eye(&node->hidden_inputs[i], eye, u)) {
            row_changed(editor, graph, index, (RowChange){ROW_EYE, i, i});
            changed = true;
        }
        ImDrawList *list = ImGui_GetWindowDrawList();
        const Attachment attached = node->attached[i];
        const bool is_attached = attached.side != SIDE_NONE && node->inputs[attached.to] != NO_NODE;
        if (is_attached) {
            show_side(list, attached.side, (ImVec2){eye.x - 17 * u, eye.y}, u);
        }
        ImGui_SetCursorScreenPos((ImVec2){corner.x + 11 * u, top + (float)i * height});
        ImGui_InvisibleButton("row", (ImVec2){(EYE_LEFT - 21) * u, height}, 0);
        ImGui_SetItemTooltip("Drag: change the order    Right-click: attach");
        ImGui_PopID();
        if (ImGui_IsItemHovered(0) && ImGui_IsMouseClicked(ImGuiMouseButton_Right)) {
            editor->menu_node = index;
            editor->menu_row = i;
            editor->menu_opens = true;
        }
        int row = i;
        if (ImGui_IsItemActivated()) {
            editor->held_row = editor->first_row = i;
        }
        // Other boxes follow only now, or they would lose an order of their own that it passes.
        if (ImGui_IsItemDeactivated() && editor->held_row != editor->first_row) {
            row_changed(editor, graph, index, (RowChange){ROW_MOVED, editor->held_row, editor->first_row});
        }
        if (ImGui_IsItemActive()) {
            // The button stays the one that was clicked, while its object moves away from it.
            row = SDL_clamp((int)SDL_floorf((ImGui_GetIO()->MousePos.y - top) / height), 0, last);
            changed = (row != editor->held_row && graph_move_input(graph, index, editor->held_row, row)) || changed;
            editor->held_row = row;
        } else if (!ImGui_IsItemHovered(0)) {
            continue;
        }
        ImGui_SetMouseCursor(ImGuiMouseCursor_Hand);
        show_row(list, corner, row, u, 0x28FFFFFF);
        // While it is dragged, the numbers of the rows change.
        if (is_attached && !ImGui_IsItemActive()) {
            show_row(list, corner, attached.to, u, 0x38FFC896);
        }
        // Boxes can have the same name, so its line shows which one this is.
        if (node->inputs[row] != NO_NODE) {
            show_line(list, output_place(editor, graph, node->inputs[row], index, row, u), input_dot(corner, row, u), u,
                RGB(255, 255, 255), true);
        }
    }
    return changed;
}

static void start_rename(Editor *editor, const Graph *graph, int index)
{
    editor->renamed = index;
    editor->rename_starts = true;
    editor->dragged = NO_NODE;
    SDL_strlcpy(editor->typed, graph->nodes[index].name, sizeof(editor->typed));
}

// Copies a node with its contents and their places to the originals, or from there to the graph. Each
// node remembers its original. Returns the copy, or NO_NODE if there is no room.
static int copy_node(Editor *editor, Graph *graph, int index, bool to_originals)
{
    Graph *from = to_originals ? graph : &originals.graph, *to = to_originals ? &originals.graph : graph;
    const Point *places = to_originals ? editor->places : originals.places;
    bool marked[GRAPH_MAX_NODES] = {false};
    marked[index] = true;
    int next = to->count;
    const int copy = graph_copy(to, from, index, !to_originals);
    for (int i = 0; copy != NO_NODE && i < from->count; i++) {
        if (graph_is_marked(from, i, marked)) {
            Node *node = to_originals ? &graph->nodes[i] : &graph->nodes[next];
            node->original = to_originals ? next : i;
            SDL_zeroa(node->own);
            (to_originals ? originals.places : editor->places)[next++] = places[i];
        }
    }
    if (copy != NO_NODE && to_originals) {
        // A file can only have one with each name.
        graph_put(to, copy, NO_NODE, from->nodes[index].name);
    }
    return copy;
}

// Counts the boxes that were made from the same original.
static int count_copies(const Graph *graph, int index)
{
    const int original = graph_first_original(&originals.graph, graph->nodes[index].original);
    int count = 0;
    for (int i = 0; i < graph->count && original != NO_NODE; i++) {
        count += graph_first_original(&originals.graph, graph->nodes[i].original) == original;
    }
    return count;
}

// As long as a single box was made from an original, both have the same name.
static void rename_original(const Graph *graph, int index)
{
    if (graph->nodes[index].kind == NODE_GROUP && count_copies(graph, index) == 1) {
        const int original = graph_first_original(&originals.graph, graph->nodes[index].original);
        graph_put(&originals.graph, original, originals.graph.nodes[original].group, graph->nodes[index].name);
    }
}

// Shows a text field instead of the name. Enter or a click elsewhere takes the new name, and
// Escape keeps the old one.
static void show_rename(Editor *editor, Graph *graph, ImVec2 corner, float u)
{
    ImGui_SetCursorScreenPos((ImVec2){corner.x + 6 * u, corner.y + 4 * u});
    ImGui_SetNextItemWidth((EYE_LEFT - 18) * u);
    if (editor->rename_starts) {
        ImGui_SetKeyboardFocusHere();
    }
    ImGui_InputText("##name", editor->typed, sizeof(editor->typed), ImGuiInputTextFlags_AutoSelectAll);
    if (editor->rename_starts || !ImGui_IsItemDeactivated()) {
        editor->rename_starts = false;
        return;
    }
    for (size_t end = SDL_strlen(editor->typed); end > 0 && editor->typed[end - 1] == ' '; end--) {
        editor->typed[end - 1] = '\0';
    }
    if (!graph_rename(graph, editor->renamed, editor->typed)) {
        // Alone in a graph, only a wrong name is refused.
        static Graph alone;
        alone.count = 0;
        const bool taken = graph_rename(&alone, graph_add(&alone, NODE_OUTPUT), editor->typed);
        editor->message = taken ? "Another node here already has this name."
                                : "A name needs a letter first, and then letters, digits or spaces.";
    }
    rename_original(graph, editor->renamed);
    editor->renamed = NO_NODE;
}

// Shows the eye of a node and what is in a Combine box. Returns true if anything changed.
static bool show_box_controls(Editor *editor, Graph *graph, int index, ImVec2 corner, float u, bool usable)
{
    const NodeKind kind = graph->nodes[index].kind;
    ImGui_PushStyleVarImVec2(ImGuiStyleVar_FramePadding, (ImVec2){4 * u, 2 * u});
    ImGui_PushStyleVar(ImGuiStyleVar_FrameRounding, 4 * u);
    // Dear ImGui doesn't know that a box can cover another one. So the covered one
    // is told that the mouse is somewhere else.
    ImGuiIO *io = ImGui_GetIO();
    const ImVec2 mouse = io->MousePos;
    if (!usable) {
        io->MousePos = (ImVec2){-SDL_MAX_SINT16, -SDL_MAX_SINT16};
    }
    ImGui_PushIDInt(index);
    if (editor->renamed == index) {
        show_rename(editor, graph, corner, u);
    }
    const ImVec2 eye = {corner.x + EYE_LEFT * u, corner.y + TITLE_HEIGHT * u / 2};
    // A group draws nothing itself, so its eye is that of its result.
    const int result = graph_result(graph, index);
    // An axis is never drawn.
    bool changed = result != NO_NODE && graph->nodes[result].kind != NODE_AXIS
        && show_eye(&graph->nodes[result].hidden, eye, u);
    if (kind == NODE_COMBINE) {
        changed = show_objects(editor, graph, index, corner, u) || changed;
    }
    ImGui_PopID();
    io->MousePos = mouse;
    ImGui_PopStyleVarEx(2);
    return changed;
}

static bool is_inside(const Editor *editor, const Graph *graph, int index, Point mouse)
{
    const Point corner = editor->places[index];
    return graph->nodes[index].group == editor->inside && mouse.x >= corner.x && mouse.x < corner.x + BOX_WIDTH
        && mouse.y >= corner.y && mouse.y < corner.y + find_height(graph, index);
}

// Where boxes overlap, this finds the one that is drawn on top.
static int find_node(const Editor *editor, const Graph *graph, Point mouse)
{
    if (editor->front != NO_NODE && is_inside(editor, graph, editor->front, mouse)) {
        return editor->front;
    }
    for (int i = graph->count - 1; i >= 0; i--) {
        if (is_inside(editor, graph, i, mouse)) {
            return i;
        }
    }
    return NO_NODE;
}

static Point under_mouse(const Editor *editor, ImVec2 mouse)
{
    const Camera camera = editor->camera;
    return (Point){camera.left + mouse.x / camera.zoom, camera.top + mouse.y / camera.zoom};
}

// Finds the dot under the mouse. If input is NULL it looks at the outputs, otherwise
// at the inputs. Returns the node it belongs to, or NO_NODE.
static int find_dot(const Editor *editor, const Graph *graph, Point mouse, int *input)
{
    const int top = find_node(editor, graph, mouse);
    double nearest = 11 * 11;
    int found = NO_NODE;
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].group != editor->inside || (input == NULL && graph->nodes[i].kind == NODE_OUTPUT)) {
            continue;
        }
        // A box that lies above this one hides its dots.
        if (top != NO_NODE && i != top && i != editor->front && (top == editor->front || top > i)) {
            continue;
        }
        const ImVec2 corner = {(float)editor->places[i].x, (float)editor->places[i].y};
        const int count = input == NULL ? 1 : count_dots(graph, i);
        for (int j = 0; j < count; j++) {
            const ImVec2 dot = input == NULL ? output_dot(corner, 1) : input_dot(corner, j, 1);
            const double x = mouse.x - dot.x, y = mouse.y - dot.y;
            if (x * x + y * y < nearest) {
                nearest = x * x + y * y;
                found = i;
                if (input != NULL) {
                    *input = j;
                }
            }
        }
    }
    // The line itself goes to a node inside of the group.
    if (found != NO_NODE && graph->nodes[found].kind == NODE_GROUP) {
        if (input == NULL) {
            return graph_result(graph, found);
        }
        graph_group_dot(graph, found, *input, &found, input);
    }
    return found;
}

// Takes the line off the input under the mouse, if there is one. The graph only
// changes when the mouse lets go, so that a refused line can go back.
static void take_line(Editor *editor, const Graph *graph, Point mouse)
{
    int input = 0;
    const int node = find_dot(editor, graph, mouse, &input);
    if (node != NO_NODE && graph->nodes[node].inputs[input] != NO_NODE) {
        editor->source = graph->nodes[node].inputs[input];
        editor->moved = node;
        editor->moved_input = input;
    }
}

// With the tick, a new line inside of a box, or a new result, goes to the original too.
static void line_changed(Editor *editor, Graph *graph, int node, int input)
{
    if (editor->inside != NO_NODE && editor->modifies) {
        graph_line_changed(graph, &originals.graph, editor->inside, node, input, editor->reason,
            sizeof(editor->reason));
    }
}

// Draws, moves or removes a connection. Returns true if the graph changed.
static bool connect_nodes(Editor *editor, Graph *graph, Point mouse)
{
    if (editor->source == NO_NODE) {
        if (ImGui_IsWindowHovered(0) && ImGui_IsMouseClicked(ImGuiMouseButton_Left)) {
            editor->message = "";
            editor->reason[0] = '\0';
            // The last target may be in another box.
            editor->moved = editor->target = NO_NODE;
            editor->source = find_dot(editor, graph, mouse, NULL);
            if (editor->source == NO_NODE) {
                take_line(editor, graph, mouse);
            }
        }
        return false;
    }
    editor->target = find_dot(editor, graph, mouse, &editor->target_input);
    const bool fits = graph_can_connect(graph, editor->source, editor->target, editor->target_input,
        editor->reason, sizeof(editor->reason));
    if (ImGui_IsMouseDown(ImGuiMouseButton_Left)) {
        return false;
    }
    const bool same = editor->target == editor->moved && editor->target_input == editor->moved_input;
    const bool removed = editor->moved != NO_NODE && !same && (fits || editor->target == NO_NODE);
    if (removed) {
        graph_set_line(graph, NO_NODE, editor->moved, editor->moved_input);
        line_changed(editor, graph, editor->moved, editor->moved_input);
    }
    if (fits && graph->nodes[editor->target].inputs[editor->target_input] != editor->source) {
        graph_set_line(graph, editor->source, editor->target, editor->target_input);
        line_changed(editor, graph, editor->target, editor->target_input);
    }
    editor->source = NO_NODE;
    return fits || removed;
}

static void show_ring(ImDrawList *list, ImVec2 dot, float u, ImU32 color)
{
    ImDrawList_AddCircleEx(list, dot, 8 * u, color, 0, 2 * u, 0);
}

// Marks every input the new line fits.
static void show_fitting_inputs(ImDrawList *list, const Editor *editor, const Graph *graph, float u)
{
    char reason[160];
    for (int i = 0; i < graph->count; i++) {
        for (int j = 0; graph->nodes[i].group == editor->inside && j < count_dots(graph, i); j++) {
            int node = i, input = j;
            if (graph->nodes[i].kind == NODE_GROUP) {
                graph_group_dot(graph, i, j, &node, &input);
            }
            if (graph_can_connect(graph, editor->source, node, input, reason, sizeof(reason))) {
                show_ring(list, input_dot(box_corner(editor, i, u), j, u), u, RGB(255, 255, 255));
            }
        }
    }
}

static void show_new_line(ImDrawList *list, const Editor *editor, const Graph *graph, ImVec2 mouse, float u)
{
    const bool refused = editor->reason[0] != '\0';
    const ImU32 color = type_colors[node_info(graph->nodes[editor->source].kind)->output];
    ImVec2 end = mouse;
    if (editor->target != NO_NODE && !refused) {
        // Snaps to the input, to show what letting go would do.
        end = input_place(editor, graph, editor->target, editor->target_input, u);
    }
    show_line(list, output_place(editor, graph, editor->source, editor->moved, editor->moved_input, u), end, u,
        refused ? RGB(240, 90, 80) : color, true);
}

// Marks the dot under the mouse if a line can start there or be taken off.
static void show_usable_dot(ImDrawList *list, const Editor *editor, const Graph *graph, Point mouse, float u)
{
    int input = 0;
    const int output = find_dot(editor, graph, mouse, NULL), node = find_dot(editor, graph, mouse, &input);
    if (output != NO_NODE) {
        show_ring(list, output_place(editor, graph, output, NO_NODE, 0, u), u, RGB(255, 255, 255));
    } else if (node != NO_NODE && graph->nodes[node].inputs[input] != NO_NODE) {
        show_ring(list, input_place(editor, graph, node, input, u), u, RGB(255, 255, 255));
    }
}

// Shows why something was refused, or else what the picture still needs.
static void show_message(ImDrawList *list, const Editor *editor, Graph *graph, ImVec2 place, float u)
{
    const ImU32 color = RGB(255, 140, 120);
    char text[160];
    int node, input;
    SDL_strlcpy(text, editor->reason[0] != '\0' ? editor->reason : editor->message, sizeof(text));
    if (graph_find_empty(graph, graph_output(graph), &node, &input)) {
        if (editor->source == NO_NODE && graph_box(graph, node, editor->inside) != NO_NODE) {
            show_ring(list, input_place(editor, graph, node, input, u), u, color);
        }
        if (editor->reason[0] == '\0') {
            const NodeKind kind = graph->nodes[node].kind;
            SDL_snprintf(text, sizeof(text), "%s of %s isn't connected, so the picture is empty.",
                input_name(kind, input), graph->nodes[node].name);
        }
    }
    ImDrawList_AddText(list, place, color, text);
}

// Moves the camera so that all nodes are visible, wherever they were dragged to.
static void fit_camera(Editor *editor, const Graph *graph, float width, float height)
{
    Point low = {SDL_MAX_SINT32, SDL_MAX_SINT32}, high = {SDL_MIN_SINT32, SDL_MIN_SINT32};
    for (int i = 0; i < graph->count; i++) {
        const Point corner = editor->places[i];
        if (graph->nodes[i].group == editor->inside) {
            low = (Point){SDL_min(low.x, corner.x), SDL_min(low.y, corner.y)};
            high = (Point){SDL_max(high.x, corner.x + BOX_WIDTH), SDL_max(high.y, corner.y + find_height(graph, i))};
        }
    }
    if (low.x > high.x) {
        low = high = (Point){0, 0};
    }
    // Inside of a group, there are names next to the boxes.
    const double margin = editor->inside == NO_NODE ? 24 : 100;
    editor->camera = camera_fit(low.x - margin, low.y - margin, high.x - low.x + 2 * margin,
        high.y - low.y + 2 * margin, width, height);
}

// Selects this node and no other. NO_NODE selects nothing.
static void select_only(Editor *editor, int node)
{
    SDL_zeroa(editor->chosen);
    editor->selected = node;
    if (node != NO_NODE) {
        editor->chosen[node] = true;
    }
}

void editor_select_nothing(Editor *editor)
{
    select_only(editor, NO_NODE);
}

// Looks into a group, or at everything if it is NO_NODE.
static void look_into(Editor *editor, int group)
{
    editor->inside = group;
    editor->front = editor->dragged = editor->renamed = editor->source = NO_NODE;
    editor->fitted = true;
    editor->modifies = false;
    select_only(editor, NO_NODE);
}

static void find_places(const Graph *graph, Point places[GRAPH_MAX_NODES])
{
    layout_nodes(graph, places);
    for (int i = 0; i < graph->count; i++) {
        const Node *node = &graph->nodes[i];
        places[i] = node->placed ? (Point){node->x, node->y} : places[i];
    }
}

void editor_restore(Editor *editor, const Graph *graph, const Graph *saved, int inside)
{
    const bool fitted = editor->fitted, modifies = editor->modifies, same = editor->inside == inside;
    find_places(graph, editor->places);
    originals.graph = *saved;
    find_places(saved, originals.places);
    // A new graph can have another node in its place, or none.
    const int node = editor->selected;
    const bool stays = same && node != NO_NODE && node < graph->count && graph->nodes[node].group == inside;
    look_into(editor, inside);
    select_only(editor, stays ? node : NO_NODE);
    editor->fitted = !same || fitted;
    editor->modifies = same && modifies;
    editor->message = "";
    editor->reason[0] = '\0';
}

// Selects every box that the frame touches.
static void select_framed(Editor *editor, const Graph *graph, Point end)
{
    const Point start = editor->frame_start;
    int count = 0, last = NO_NODE;
    for (int i = 0; i < graph->count; i++) {
        const Point place = editor->places[i];
        editor->chosen[i] = graph->nodes[i].group == editor->inside && SDL_max(start.x, end.x) > place.x
            && SDL_min(start.x, end.x) < place.x + BOX_WIDTH
            && SDL_max(start.y, end.y) > place.y && SDL_min(start.y, end.y) < place.y + find_height(graph, i);
        count += editor->chosen[i];
        last = editor->chosen[i] ? i : last;
    }
    editor->selected = count == 1 ? last : NO_NODE;
}

static void move_chosen(Editor *editor, const Graph *graph, Point to)
{
    const Point from = editor->places[editor->dragged];
    for (int i = 0; i < graph->count; i++) {
        if (graph_is_marked(graph, i, editor->chosen)) {
            editor->places[i] = point_move(editor->places[i], to.x - from.x, to.y - from.y);
        }
    }
}

// Returns the node to highlight, or NO_NODE.
static int handle_mouse(Editor *editor, const Graph *graph, ImVec2 mouse)
{
    const bool hovered = ImGui_IsWindowHovered(0);
    const float wheel = ImGui_GetIO()->MouseWheel;
    if (hovered && wheel != 0) {
        editor->camera = camera_zoom(editor->camera, mouse.x, mouse.y, SDL_pow(1.15, wheel));
        editor->fitted = false;
    }
    if (!ImGui_IsMouseDown(ImGuiMouseButton_Left)) {
        editor->dragged = NO_NODE;
    }
    if (!ImGui_IsMouseDown(ImGuiMouseButton_Middle)) {
        editor->panning = false;
    }
    const Point point = under_mouse(editor, mouse);
    if (editor->dragged != NO_NODE) {
        move_chosen(editor, graph, (Point){point.x - editor->grip.x, point.y - editor->grip.y});
        return editor->dragged;
    }
    if (editor->framing) {
        select_framed(editor, graph, point);
        editor->framing = ImGui_IsMouseDown(ImGuiMouseButton_Left);
        return NO_NODE;
    }
    if (editor->panning) {
        // A click without moving changes nothing.
        editor->fitted = editor->fitted && point.x == editor->grip.x && point.y == editor->grip.y;
        editor->camera.left += editor->grip.x - point.x;
        editor->camera.top += editor->grip.y - point.y;
        return NO_NODE;
    }
    const int node = hovered ? find_node(editor, graph, point) : NO_NODE;
    if (ImGui_IsAnyItemHovered() && !ImGui_IsMouseClicked(ImGuiMouseButton_Middle)) {
        // The mouse is on a slider in a box, which handles it. In front, the box also has room to grow.
        if (node != NO_NODE && ImGui_IsMouseClicked(ImGuiMouseButton_Left)) {
            editor->front = node;
            if (!editor->chosen[node]) {
                select_only(editor, node);
            }
        }
        return node;
    }
    if (hovered && ImGui_IsMouseClicked(ImGuiMouseButton_Left)) {
        if (node == NO_NODE || !editor->chosen[node]) {
            select_only(editor, node);
        }
    }
    if (hovered && ImGui_IsMouseClicked(ImGuiMouseButton_Middle)) {
        editor->panning = true;
        editor->grip = point;
    } else if (node != NO_NODE && graph->nodes[node].kind == NODE_GROUP && ImGui_IsMouseReleased(ImGuiMouseButton_Left)
        && ImGui_GetIO()->MouseClickedLastCount[ImGuiMouseButton_Left] == 2
        && point.y >= editor->places[node].y + TITLE_HEIGHT) {
        // Not before the button is let go, or it would press what appears under the mouse.
        look_into(editor, node);
        return NO_NODE;
    } else if (node != NO_NODE && ImGui_IsMouseDoubleClicked(ImGuiMouseButton_Left)
        && point.y < editor->places[node].y + TITLE_HEIGHT) {
        start_rename(editor, graph, node);
    } else if (node != NO_NODE && ImGui_IsMouseClicked(ImGuiMouseButton_Left)) {
        editor->fitted = false;
        editor->dragged = editor->front = node;
        editor->grip = (Point){point.x - editor->places[node].x, point.y - editor->places[node].y};
    } else if (hovered && node == NO_NODE && ImGui_IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        editor->fitted = true;
    } else if (hovered && node == NO_NODE && ImGui_IsMouseClicked(ImGuiMouseButton_Left)) {
        editor->framing = true;
        editor->frame_start = point;
    }
    return node;
}

// Gives every group in this one an original, as if the user had made them.
static void add_originals(Editor *editor, Graph *graph, int group)
{
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].kind == NODE_GROUP && graph->nodes[i].group == group) {
            // The inner ones first, so that a copy of the outer one still knows their originals.
            add_originals(editor, graph, i);
            if (copy_node(editor, graph, i, true) == NO_NODE) {
                editor->message = "The menu has no room for all boxes, so you can't add some of them again.";
            }
        }
    }
}

void editor_arrange(Editor *editor, Graph *graph, const Graph *saved)
{
    find_places(graph, editor->places);
    originals.graph = *saved;
    find_places(&originals.graph, originals.places);
    editor->inside = NO_NODE;
    editor->fitted = true;
    editor->panning = false;
    editor->dragged = NO_NODE;
    editor->front = NO_NODE;
    editor->framing = false;
    select_only(editor, NO_NODE);
    editor->renamed = NO_NODE;
    editor->updated = NO_NODE;
    editor->source = NO_NODE;
    editor->target = NO_NODE;
    editor->message = "";
    editor->reason[0] = '\0';
    if (saved->count == 0) {
        add_originals(editor, graph, NO_NODE);
    }
}

static void store_places(Graph *graph, const Point places[GRAPH_MAX_NODES])
{
    for (int i = 0; i < graph->count; i++) {
        graph->nodes[i].placed = true;
        graph->nodes[i].x = places[i].x;
        graph->nodes[i].y = places[i].y;
    }
}

const Graph *editor_store_places(const Editor *editor, Graph *graph)
{
    store_places(graph, editor->places);
    store_places(&originals.graph, originals.places);
    return &originals.graph;
}

static bool begin_menu(const char *name)
{
    if (!ImGui_BeginPopup(name, 0)) {
        return false;
    }
    if (ImGui_IsKeyPressed(ImGuiKey_Escape)) {
        ImGui_CloseCurrentPopup();
    }
    ImGui_TextDisabled("%s", name);
    return true;
}

// Makes the selected boxes into one, and lets the user type its name.
static bool group_chosen(Editor *editor, Graph *graph)
{
    const int group = graph_group(graph, editor->chosen, editor->reason, sizeof(editor->reason));
    if (group == NO_NODE) {
        return false;
    }
    editor->reason[0] = '\0';
    Point sum = {0, 0};
    int count = 0;
    for (int i = 0; i < group; i++) {
        if (editor->chosen[i]) {
            sum = point_move(sum, editor->places[i].x, editor->places[i].y);
            count++;
        }
    }
    editor->places[group] = (Point){sum.x / count, sum.y / count};
    if (copy_node(editor, graph, group, true) == NO_NODE) {
        editor->message = "The menu has no room for it, so you can't add it again.";
    }
    editor->front = group;
    select_only(editor, group);
    start_rename(editor, graph, group);
    editor->fitted = false;
    return true;
}

// When a box is taken apart, its contents don't belong to its original anymore.
static void leave_original(Graph *graph, int box)
{
    for (int i = 0; i < graph->count; i++) {
        Node *node = &graph->nodes[i];
        // A box from the menu, put in later, has an original of its own.
        if (graph_box(graph, i, box) != NO_NODE && graph->nodes[box].original != NO_NODE
            && graph_box(&originals.graph, node->original, graph->nodes[box].original) != NO_NODE) {
            // What was changed only in that original is now its own.
            const Node *original = &originals.graph.nodes[node->original];
            for (int j = 0; j < (int)SDL_arraysize(node->own); j++) {
                node->own[j] = node->own[j] || original->own[j];
            }
            node->original = original->original;
        }
    }
}

// With contents, everything inside of the selected groups goes too. Returns true if a node is gone.
static bool delete_chosen(Editor *editor, Graph *graph, bool contents)
{
    const int before = graph->count;
    editor->reason[0] = '\0';
    editor->message = "";
    // All of this must be known before the first node is gone.
    bool everywhere[GRAPH_MAX_NODES] = {false}, in_originals[GRAPH_MAX_NODES] = {false};
    for (int i = 0; contents && editor->inside != NO_NODE && editor->modifies && i < before; i++) {
        if (editor->chosen[i]) {
            graph_mark_copies(graph, &originals.graph, editor->inside, i, everywhere, in_originals);
        }
    }
    for (int i = 0; i < before; i++) {
        editor->chosen[i] = editor->chosen[i] || everywhere[i];
    }
    for (int i = 0; contents && i < before; i++) {
        editor->chosen[i] = graph_is_marked(graph, i, editor->chosen);
    }
    for (int i = 0; i < originals.graph.count; i++) {
        in_originals[i] = graph_is_marked(&originals.graph, i, in_originals);
    }
    // The box that is open can be inside of a copy of what is deleted.
    const bool leaves = editor->inside != NO_NODE && editor->chosen[editor->inside];
    while (editor->inside != NO_NODE && editor->chosen[editor->inside]) {
        editor->inside = graph->nodes[editor->inside].group;
    }
    // From the last one, because every later node gets a new number.
    for (int i = before - 1; i >= 0; i--) {
        if (editor->chosen[i] && graph->nodes[i].kind == NODE_OUTPUT) {
            editor->message = "Output can't be deleted, because it shows the picture.";
        } else if (editor->chosen[i]) {
            leave_original(graph, i);
            graph_remove(graph, i);
            editor->inside -= editor->inside > i;
            SDL_memmove(&editor->places[i], &editor->places[i + 1], (size_t)(graph->count - i) * sizeof(Point));
        }
    }
    for (int i = originals.graph.count - 1; i >= 0; i--) {
        if (in_originals[i]) {
            graph_remove_original(graph, &originals.graph, i);
            SDL_memmove(&originals.places[i], &originals.places[i + 1],
                (size_t)(originals.graph.count - i) * sizeof(Point));
        }
    }
    if (graph->count == before) {
        return false;
    }
    editor->front = NO_NODE;
    select_only(editor, NO_NODE);
    editor->fitted = false;
    if (leaves) {
        look_into(editor, editor->inside);
    }
    return true;
}

// Lets the user choose which settings of a node are on the box around it.
static void show_outside_menu(Graph *graph, int index)
{
    const Node *node = &graph->nodes[index];
    if (setting_count(node) == 0 || !ImGui_BeginMenu("Show outside")) {
        return;
    }
    // The normal color of a checkbox is too dark here.
    ImGui_PushStyleColor(ImGuiCol_FrameBg, RGB(58, 74, 110));
    for (int i = 0; i < setting_count(node); i++) {
        bool shown = node->shown[i];
        if (setting_is_showable(node, i) && ImGui_Checkbox(node_info(node->kind)->settings[i].name, &shown)) {
            graph_show_setting(graph, &originals.graph, index, i, shown);
        }
    }
    ImGui_PopStyleColor();
    ImGui_EndMenu();
}

// Lets the user choose what is different in every variation.
static bool show_vary_menu(Editor *editor, Graph *graph, int index)
{
    const Node before = graph->nodes[index];
    int count = setting_count(&before);
    while (count > 0 && !variation_is_possible(before.kind, count - 1)) {
        count--;
    }
    if (count == 0 || !ImGui_BeginMenu("Vary")) {
        return false;
    }
    ImGui_PushStyleColor(ImGuiCol_FrameBg, RGB(58, 74, 110));
    bool changed = false;
    for (int i = 0; i < count; i++) {
        const bool possible = variation_is_possible(before.kind, i) && setting_is_used(&before, i);
        changed = (possible && show_range(graph, index, i)) || changed;
    }
    ImGui_PopStyleColor();
    ImGui_EndMenu();
    if (changed) {
        editor_changed(editor, graph, index, &before);
    }
    return changed;
}

// Lets the user replace what is inside of a box with a drawing.
static void show_update_menu(Editor *editor, const Graph *graph, int box)
{
    // Otherwise its original would also need the new nodes.
    const bool possible = editor->inside == NO_NODE || !editor->modifies;
    const char *file = graph->nodes[box].text;
    char label[NODE_TEXT_SIZE + 16];
    SDL_snprintf(label, sizeof(label), "Update from %s", file);
    const bool same = file[0] != '\0' && ImGui_MenuItemEx(label, NULL, false, possible);
    const bool another = ImGui_MenuItemEx("Replace with a drawing...", NULL, false, possible);
    if (same || another) {
        editor->updated = box;
        editor->updates_other = another;
    }
}

// Renames, groups or deletes the selected nodes with a key or the menu of a right click.
// Returns true if the graph changed.
static bool change_node(Editor *editor, Graph *graph, Point mouse)
{
    const bool busy = editor->source != NO_NODE || editor->dragged != NO_NODE || editor->framing;
    if (ImGui_IsWindowHovered(0) && ImGui_IsMouseClicked(ImGuiMouseButton_Right) && !busy) {
        const int node = find_node(editor, graph, mouse);
        if (node == NO_NODE || !editor->chosen[node]) {
            select_only(editor, node);
        }
        if (node != NO_NODE) {
            ImGui_OpenPopup("Node", 0);
        }
    }
    // While a number is typed, or a color is picked, the key doesn't belong to the node.
    const bool pressed = ImGui_IsKeyPressed(ImGuiKey_Delete);
    bool chosen = pressed && !busy && !ImGui_GetIO()->WantTextInput
        && !ImGui_IsPopupOpen(NULL, ImGuiPopupFlags_AnyPopup);
    if (ImGui_IsKeyPressed(ImGuiKey_F2) && editor->selected != NO_NODE && !busy && !ImGui_GetIO()->WantTextInput
        && !ImGui_IsPopupOpen(NULL, ImGuiPopupFlags_AnyPopup)) {
        start_rename(editor, graph, editor->selected);
    }
    bool changed = false, apart = false;
    const bool is_group = editor->selected != NO_NODE && graph->nodes[editor->selected].kind == NODE_GROUP;
    if (begin_menu("Node")) {
        if (ImGui_MenuItemEx("Rename", "F2", false, editor->selected != NO_NODE)) {
            start_rename(editor, graph, editor->selected);
        }
        changed = ImGui_MenuItem("Make a node") && group_chosen(editor, graph);
        if (is_group && ImGui_MenuItem("Open")) {
            look_into(editor, editor->selected);
        }
        if (editor->inside != NO_NODE) {
            // It has to be another box than before, or there is nothing to do.
            const bool possible = editor->selected != NO_NODE
                && graph_result(graph, editor->selected) != graph_result(graph, editor->inside);
            if (ImGui_MenuItemEx("Use as result", NULL, false, possible)
                && graph_use_result(graph, editor->selected, editor->reason, sizeof(editor->reason))) {
                line_changed(editor, graph, editor->inside, GRAPH_RESULT);
                changed = true;
            }
        }
        if (editor->inside != NO_NODE && editor->selected != NO_NODE) {
            show_outside_menu(graph, editor->selected);
        }
        if (editor->selected != NO_NODE) {
            changed = show_vary_menu(editor, graph, editor->selected) || changed;
        }
        if (is_group) {
            show_update_menu(editor, graph, editor->selected);
        }
        apart = is_group && ImGui_MenuItem("Take apart");
        chosen = ImGui_MenuItemEx("Delete", "Del", false, true) || pressed;
        if (chosen) {
            ImGui_CloseCurrentPopup();
        }
        if (ImGui_MenuItemEx("Help", "F1", false, editor->selected != NO_NODE)) {
            help_window_open(node_info(graph->nodes[editor->selected].kind)->name);
        }
        ImGui_EndPopup();
    }
    return changed || ((chosen || apart) && delete_chosen(editor, graph, !apart));
}

// Each group holds the kinds after the group before it, up to its last one.
static const struct {
    const char *name;
    NodeKind last;
} groups[] = {{"Shapes", NODE_PAINT}, {"Place", NODE_AXIS}, {"Look", NODE_OUTLINE}, {"Finish", NODE_TILESET}};

// Lists the nodes the user has made. Returns the new copy of one, or NO_NODE.
static int show_originals(Editor *editor, Graph *graph)
{
    const Graph *from = &originals.graph;
    int added = NO_NODE;
    if (!ImGui_BeginMenu("My nodes")) {
        return NO_NODE;
    }
    for (int i = 0; i < from->count; i++) {
        ImGui_PushIDInt(i);
        const int first = graph->count;
        if (from->nodes[i].group == NO_NODE && ImGui_MenuItem(from->nodes[i].name)) {
            added = copy_node(editor, graph, i, false);
            editor->message = added == NO_NODE ? "There is no room for so many nodes." : "";
        }
        if (added != NO_NODE && first < graph->count) {
            for (int j = first; j < graph->count; j++) {
                editor->places[j] = point_move(editor->places[j], editor->menu.x - originals.places[i].x,
                    editor->menu.y - originals.places[i].y);
            }
        }
        ImGui_PopID();
    }
    ImGui_Separator();
    editor->wants_drawing = ImGui_MenuItem("From another drawing...");
    ImGui_SetItemTooltip("Adds a whole drawing as one node, such as a tree for a forest");
    ImGui_EndMenu();
    return added;
}

// Places the copies of what was added at the same distance from the result of their box.
static void place_added(const Editor *editor, const Graph *graph, Added added, const Graph *to, Point *places, int next)
{
    const int box = graph->nodes[added.root].group, result = graph_box(graph, graph_result(graph, box), box);
    for (int i = next; i < to->count; i++) {
        const int part = (i - next) % added.size, other = to->nodes[i - part + added.root - added.first].group;
        const int same = graph_box(to, graph_result(to, other), other);
        const Point from = result == NO_NODE || same == NO_NODE ? (Point){0, 0} : editor->places[result];
        const Point there = result == NO_NODE || same == NO_NODE ? (Point){0, 0} : places[same];
        places[i] = point_move(editor->places[added.first + part], there.x - from.x, there.y - from.y);
    }
}

// Puts what was added inside of a box into its original too. If it can't, it is not added at all.
static bool add_to_original(Editor *editor, Graph *graph, int first, int index)
{
    const Added added = {first, graph->count - first, index};
    const int count = graph->count, all = originals.graph.count;
    if (!graph_add_to_original(graph, &originals.graph, added, editor->reason, sizeof(editor->reason))) {
        graph->count = first;
        return false;
    }
    place_added(editor, graph, added, graph, editor->places, count);
    place_added(editor, graph, added, &originals.graph, originals.places, all);
    return true;
}

// Puts a new node where the menu was, into the box that is open. Everything from first on belongs to it.
static bool place_new(Editor *editor, Graph *graph, int first, int added, const char *name)
{
    graph_put(graph, added, editor->inside, name);
    editor->places[added] = editor->menu;
    if (editor->inside != NO_NODE && editor->modifies && !add_to_original(editor, graph, first, added)) {
        return false;
    }
    editor->reason[0] = '\0';
    editor->front = added;
    select_only(editor, added);
    editor->fitted = false;
    return true;
}

// Puts everything that the output uses into one box, which gives what the output had. Returns the box, or NO_NODE.
static int group_drawing(Editor *editor, Graph *graph)
{
    const int output = graph_output(graph), source = graph->nodes[output].inputs[0];
    if (graph->nodes[output].kind != NODE_OUTPUT || source == NO_NODE
        || node_info(graph->nodes[source].kind)->output == VALUE_IMAGE) {
        editor->message = source == NO_NODE ? "Nothing is connected to the Output of that drawing."
                                            : "That drawing ends with a node that can't be inside of a box.";
        return NO_NODE;
    }
    bool chosen[GRAPH_MAX_NODES] = {false};
    int count = 1, box = graph_box(graph, source, NO_NODE);
    chosen[box] = true;
    // Every round goes at least one node further back, until nothing is new.
    for (int before = 0; before < count;) {
        before = count;
        for (int i = 0; i < graph->count * NODE_MAX_INPUTS; i++) {
            const int node = i / NODE_MAX_INPUTS, input = graph->nodes[node].inputs[i % NODE_MAX_INPUTS];
            const int from = input == NO_NODE ? NO_NODE : graph_box(graph, input, NO_NODE);
            if (from != NO_NODE && !chosen[from] && chosen[graph_box(graph, node, NO_NODE)]) {
                chosen[from] = true;
                count++;
            }
        }
    }
    for (int i = 0; i < graph->count; i++) {
        // It was copied from something that only the other file has.
        graph->nodes[i].original = NO_NODE;
        SDL_zeroa(graph->nodes[i].own);
    }
    return count == 1 && graph->nodes[box].kind == NODE_GROUP ? box
        : graph_group(graph, chosen, editor->reason, sizeof(editor->reason));
}

void editor_find_room(Editor *editor, const Graph *graph)
{
    bool any = false;
    Point room = {0, 0};
    for (int i = 0; i < graph->count; i++) {
        if (graph->nodes[i].group == editor->inside) {
            const Point place = editor->places[i];
            const double below = place.y + find_height(graph, i) + 24;
            room = any ? (Point){SDL_min(room.x, place.x), SDL_max(room.y, below)} : (Point){place.x, below};
            any = true;
        }
    }
    editor->menu = room;
}

// Copies that drawing as one box with this name. It is also in "My nodes" then. Returns the box, or NO_NODE.
static int add_drawing(Editor *editor, Graph *graph, Graph *other, const char *name, const char *file)
{
    static Point places[GRAPH_MAX_NODES];
    const int first = graph->count, box = group_drawing(editor, other);
    if (box == NO_NODE) {
        return NO_NODE;
    }
    find_places(other, places);
    // Otherwise it keeps the name of a box.
    graph_rename(other, box, name);
    Node *from = &other->nodes[box];
    // A name that is cut off would be that of another file.
    SDL_strlcpy(from->text, SDL_strlen(file) < sizeof(from->text) ? file : "", sizeof(from->text));
    const int added = graph_copy(graph, other, box, true);
    if (added == NO_NODE) {
        editor->message = "There is no room for so many nodes.";
        return NO_NODE;
    }
    bool marked[GRAPH_MAX_NODES] = {false};
    marked[box] = true;
    for (int i = 0, next = first; i < other->count; i++) {
        if (graph_is_marked(other, i, marked)) {
            editor->places[next++] = places[i];
        }
    }
    editor->message = "";
    add_originals(editor, graph, added);
    if (copy_node(editor, graph, added, true) == NO_NODE) {
        editor->message = "The menu has no room for this drawing, so you can't add it from there again.";
    }
    return added;
}

bool editor_add_drawing(Editor *editor, Graph *graph, Graph *other, const char *name, const char *file)
{
    const int first = graph->count, added = add_drawing(editor, graph, other, name, file);
    char own[NODE_NAME_SIZE];
    SDL_strlcpy(own, added != NO_NODE ? graph->nodes[added].name : "", sizeof(own));
    return added != NO_NODE && place_new(editor, graph, first, added, own);
}

int editor_count_drawings(const Graph *graph, int box)
{
    if (graph->nodes[box].text[0] == '\0') {
        return 1;
    }
    int count = 0;
    for (int i = 0; i < graph->count; i++) {
        count += graph->nodes[i].kind == NODE_GROUP && SDL_strcmp(graph->nodes[i].text, graph->nodes[box].text) == 0;
    }
    return count;
}

// Removes a box with everything inside. Returns where the other node is after that.
static int remove_box(Editor *editor, Graph *graph, int box, int other)
{
    bool marked[GRAPH_MAX_NODES] = {false};
    marked[box] = true;
    for (int i = 0; i < graph->count; i++) {
        marked[i] = graph_is_marked(graph, i, marked);
    }
    while (editor->inside != NO_NODE && marked[editor->inside]) {
        editor->inside = graph->nodes[editor->inside].group;
    }
    // From the last one, because every later node gets a new number.
    for (int i = graph->count - 1; i >= 0; i--) {
        if (marked[i]) {
            graph_remove(graph, i);
            editor->inside -= editor->inside > i;
            other -= other > i;
            SDL_memmove(&editor->places[i], &editor->places[i + 1], (size_t)(graph->count - i) * sizeof(Point));
        }
    }
    return other;
}

// Removes this box from "My nodes", if nothing in the drawing was made from it anymore.
static void forget_original(Graph *graph, int original)
{
    bool marked[GRAPH_MAX_NODES] = {false};
    Graph *all = &originals.graph;
    marked[original] = true;
    if (all->nodes[original].group != NO_NODE) {
        return;
    }
    for (int i = 0; i < all->count; i++) {
        marked[i] = graph_is_marked(all, i, marked);
    }
    for (int i = 0; i < graph->count + all->count; i++) {
        const int used = i < graph->count ? graph->nodes[i].original : all->nodes[i - graph->count].original;
        if (used != NO_NODE && marked[used] && (i < graph->count || !marked[i - graph->count])) {
            return;
        }
    }
    for (int i = all->count - 1; i >= 0; i--) {
        if (marked[i]) {
            graph_remove_original(graph, all, i);
            SDL_memmove(&originals.places[i], &originals.places[i + 1], (size_t)(all->count - i) * sizeof(Point));
        }
    }
}

bool editor_update_drawing(Editor *editor, Graph *graph, Graph *other, int box, const char *file, bool all)
{
    // No file has this name, so it finds the boxes that still have to be replaced.
    static const char *const waiting = "\n";
    char old[NODE_TEXT_SIZE], name[NODE_NAME_SIZE];
    SDL_strlcpy(old, graph->nodes[box].text, sizeof(old));
    for (int i = 0; i < graph->count; i++) {
        Node *node = &graph->nodes[i];
        if (i == box || (all && node->kind == NODE_GROUP && SDL_strcmp(node->text, old) == 0)) {
            SDL_strlcpy(node->text, waiting, sizeof(node->text));
        }
    }
    int updated = NO_NODE;
    bool room = true;
    for (int i = 0; i < graph->count; i++) {
        if (SDL_strcmp(graph->nodes[i].text, waiting) != 0) {
            continue;
        }
        SDL_strlcpy(name, graph->nodes[i].name, sizeof(name));
        const int original = graph->nodes[i].original;
        // The first one brings the drawing into "My nodes", and the others are copies from there.
        const int again = updated != NO_NODE ? graph->nodes[updated].original : NO_NODE;
        int added = !room ? NO_NODE : again != NO_NODE ? copy_node(editor, graph, again, false)
            : add_drawing(editor, graph, other, name, file);
        room = room && added != NO_NODE;
        if (!room) {
            SDL_strlcpy(graph->nodes[i].text, old, sizeof(old));
            continue;
        }
        graph_take_place(graph, i, added);
        editor->places[added] = editor->places[i];
        added = remove_box(editor, graph, i, added);
        graph_put(graph, added, graph->nodes[added].group, name);
        if (original != NO_NODE && original < originals.graph.count) {
            forget_original(graph, original);
        }
        const int kept = graph->nodes[added].original;
        if (kept != NO_NODE) {
            graph_put(&originals.graph, kept, NO_NODE, name);
        }
        updated = added;
        i = -1;
    }
    if (updated != NO_NODE) {
        editor->front = NO_NODE;
        select_only(editor, updated);
    }
    if (!room) {
        editor->message = "There is no room for so many nodes.";
    }
    return updated != NO_NODE;
}

// A right click on the background opens a menu with all nodes. Returns true if the user
// has added one.
static bool show_add_menu(Editor *editor, Graph *graph, Point mouse)
{
    if (ImGui_IsWindowHovered(0) && ImGui_IsMouseClicked(ImGuiMouseButton_Right) && editor->source == NO_NODE
        && editor->dragged == NO_NODE && find_node(editor, graph, mouse) == NO_NODE) {
        editor->menu = mouse;
        ImGui_OpenPopup("Add a node", 0);
    }
    if (!begin_menu("Add a node")) {
        return false;
    }
    int added = NO_NODE, kind = 0;
    const int first = graph->count;
    const bool possible = graph->count < GRAPH_MAX_NODES;
    for (int i = 0; i < (int)SDL_arraysize(groups); i++) {
        const bool open = ImGui_BeginMenu(groups[i].name);
        for (; kind <= (int)groups[i].last; kind++) {
            if (open && ImGui_MenuItemEx(node_info((NodeKind)kind)->name, NULL, false, possible)) {
                added = graph_add(graph, (NodeKind)kind);
                const int surface = graph_shape_surface((NodeKind)kind);
                // Light and shadow only come when the user asks for them.
                if (surface >= 0) {
                    graph->nodes[added].settings[surface] = SHAPE_FLAT;
                }
                const int color = graph_first_shade((NodeKind)kind);
                // A single color, and the user adds the shades.
                if (color >= 0) {
                    double *settings = graph->nodes[added].settings;
                    settings[0] = kind == NODE_COLORIZE ? COLORIZE_CUSTOM : settings[0];
                    settings[color + RAMP_DARKS] = settings[color + RAMP_LIGHTS] = 0;
                }
            }
        }
        if (open) {
            ImGui_EndMenu();
        }
    }
    const int made = show_originals(editor, graph);
    ImGui_EndPopup();
    if (added == NO_NODE && made == NO_NODE) {
        return false;
    }
    // Not the name it has now, because that got a number if it is taken outside.
    const char *name = made == NO_NODE ? node_info(graph->nodes[added].kind)->name
                                       : originals.graph.nodes[graph->nodes[made].original].name;
    added = added == NO_NODE ? made : added;
    return place_new(editor, graph, first, added, name);
}

// Returns true if the first object can be attached to the second one.
static bool can_attach(const Graph *graph, int index, int input, int to)
{
    // Too big for the stack.
    static Graph copy;
    copy = *graph;
    return to != input && graph_attach(&copy, index, input, (Attachment){SIDE_ABOVE, to, 0});
}

// Released becomes true at the end of a drag.
static bool show_length(const char *id, const char *format, double *length, bool *released)
{
    const NumberInfo info = {-1024, 1024, 32, format, NULL, false};
    ImGui_SetNextItemWidth(ImGui_GetFontSize() * 9);
    const bool changed = show_number(id, &info, length);
    *released = *released || ImGui_IsItemDeactivatedAfterEdit();
    return changed;
}

// A right click on a name in a Combine box attaches that object to another one.
// Returns true if something changed.
static bool show_attach_menu(Editor *editor, Graph *graph, ImDrawList *list, float u)
{
    if (editor->menu_opens) {
        ImGui_OpenPopup("Attach", 0);
        editor->menu_opens = false;
    }
    if (!begin_menu("Attach")) {
        return false;
    }
    static const char *const sides[] = {"Free", "Above", "Below", "Left of", "Right of", "On the middle of"};
    const int index = editor->menu_node, row = editor->menu_row;
    const Node *node = &graph->nodes[index];
    const ImVec2 corner = box_corner(editor, index, u);
    Attachment attached = node->attached[row];
    bool changed = false, released = false;
    // Starts with the closest object before this one.
    int first = attached.side != SIDE_NONE ? attached.to : row - 1;
    for (int i = 0; i < 2 * NODE_MAX_INPUTS && !can_attach(graph, index, row, first); i++) {
        first = first > 0 ? first - 1 : NODE_MAX_INPUTS - 1;
    }
    const bool possible = can_attach(graph, index, row, first);
    for (int side = SIDE_NONE; side <= SIDE_MIDDLE; side++) {
        ImGui_BeginDisabled(side != SIDE_NONE && !possible);
        if (ImGui_RadioButton(sides[side], attached.side == (Side)side)) {
            attached.side = (Side)side;
            attached.to = side == SIDE_NONE ? attached.to : first;
            changed = true;
        }
        ImGui_EndDisabled();
    }
    if (!possible) {
        ImGui_TextDisabled("All others need this one.");
    }
    show_row(list, corner, row, u, 0x28FFFFFF);
    if (attached.side != SIDE_NONE) {
        ImGui_Separator();
    }
    for (int i = 0; attached.side != SIDE_NONE && i < NODE_MAX_INPUTS; i++) {
        if (i == row || node->inputs[i] == NO_NODE) {
            continue;
        }
        ImGui_PushIDInt(i);
        ImGui_BeginDisabled(!can_attach(graph, index, row, i));
        if (ImGui_RadioButton(visible_name(graph, node->inputs[i], editor->inside), attached.to == i)) {
            attached.to = i;
            changed = true;
        }
        // Many can have the same name, so this shows which one it is.
        if (ImGui_IsItemHovered(0)) {
            show_row(list, corner, i, u, 0x38FFC896);
            show_line(list, output_place(editor, graph, node->inputs[i], index, i, u), input_dot(corner, i, u), u,
                RGB(255, 255, 255), true);
        }
        ImGui_EndDisabled();
        ImGui_PopID();
    }
    if (attached.side != SIDE_NONE && attached.side != SIDE_MIDDLE) {
        const bool sideways = attached.side == SIDE_LEFT || attached.side == SIDE_RIGHT;
        const bool slid = show_length("##distance", "Distance  %.0f", &attached.distance, &released);
        changed = show_length("##shift", sideways ? "Down  %.0f" : "Right  %.0f", &attached.shift, &released) || slid
            || changed;
    }
    ImGui_EndPopup();
    changed = changed && graph_attach(graph, index, row, attached);
    if (released || (changed && !ImGui_IsMouseDown(ImGuiMouseButton_Left))) {
        row_changed(editor, graph, index, (RowChange){ROW_ATTACHED, row, row});
    }
    return changed;
}

// Inside of a group, the button or Escape goes out of it.
static void show_way_out(Editor *editor, const Graph *graph, float normal)
{
    if (editor->inside == NO_NODE) {
        return;
    }
    const bool escape = ImGui_IsKeyPressed(ImGuiKey_Escape) && editor->renamed == NO_NODE
        && !ImGui_GetIO()->WantTextInput && !editor->had_menu;
    const Point corner = editor->corner;
    ImGui_SetCursorScreenPos((ImVec2){(float)corner.x + 12 * normal, (float)corner.y + 12 * normal});
    const bool leaves = ImGui_Button("Back") || escape;
    ImGui_SameLine();
    ImGui_Text("Inside of %s", graph->nodes[editor->inside].name);
    const int copies = count_copies(graph, editor->inside);
    if (copies > 0) {
        ImGui_SameLineEx(0, 30 * normal);
        // The normal color of the box is too dark on this background.
        ImGui_PushStyleColor(ImGuiCol_FrameBg, RGB(58, 74, 110));
        ImGui_Checkbox("Modify the original", &editor->modifies);
        ImGui_PopStyleColor();
        ImGui_SameLine();
        ImGui_TextDisabled(copies == 1 ? "(only this box uses it)" : "(%d boxes use it)", copies);
    }
    if (leaves) {
        look_into(editor, graph->nodes[editor->inside].group);
    }
}

// The graph and the originals before a change.
static Graph watched[2];

void editor_watch(const Graph *graph)
{
    watched[0] = *graph;
    watched[1] = originals.graph;
}

bool editor_record(Graph *graph, int frame, bool all)
{
    const bool room = animation_record(graph, &watched[0], frame, all);
    return animation_record(&originals.graph, &watched[1], frame, all) && room;
}

void editor_changed(Editor *editor, Graph *graph, int node, const Node *before)
{
    graph_changed(graph, &originals.graph, editor->inside, node, before, editor->modifies);
}

// Shows the name and the kind of a node when the mouse stays on it, because both are hard to read in a small box.
static void show_node_tooltip(const Graph *graph, int node)
{
    static int last = NO_NODE;
    static double since;
    if (node != last) {
        last = node;
        since = ImGui_GetTime();
    }
    // Not at once, or it would flicker while the mouse moves over many nodes.
    if (node != NO_NODE && ImGui_GetTime() - since > 0.3 && ImGui_BeginTooltip()) {
        ImGui_TextUnformatted(graph->nodes[node].name);
        ImGui_TextDisabled("%s", node_info(graph->nodes[node].kind)->name);
        ImGui_EndTooltip();
    }
}

bool show_nodes(Editor *editor, Graph *graph)
{
    const ImVec2 corner = ImGui_GetCursorScreenPos(), size = ImGui_GetContentRegionAvail();
    const float width = SDL_max(size.x, 1), height = SDL_max(size.y, 1);
    editor->corner = (Point){corner.x, corner.y};
    const float normal = ImGui_GetFontSize() / 16;
    if (editor->fitted) {
        fit_camera(editor, graph, width / normal, height / normal);
    }
    // Keeping the mouse inside means that no box can get lost outside.
    const ImVec2 mouse = ImGui_GetIO()->MousePos;
    const ImVec2 inside = {SDL_clamp(mouse.x - corner.x, 0, width) / normal,
        SDL_clamp(mouse.y - corner.y, 0, height) / normal};
    bool changed = editor->dragged == NO_NODE && connect_nodes(editor, graph, under_mouse(editor, inside));
    int highlighted = editor->source == NO_NODE ? handle_mouse(editor, graph, inside) : NO_NODE;
    if (change_node(editor, graph, under_mouse(editor, inside))) {
        highlighted = NO_NODE;
        changed = true;
    }

    changed = show_add_menu(editor, graph, under_mouse(editor, inside)) || changed;

    const float u = (float)editor->camera.zoom * normal;
    ImDrawList *list = ImGui_GetWindowDrawList();
    show_lines(list, editor, graph, u, highlighted);
    const int top = find_node(editor, graph, under_mouse(editor, inside));
    ImGui_PushFontFloat(NULL, 16 * (float)editor->camera.zoom);
    for (int i = 0; i <= graph->count; i++) {
        // The one in front comes last instead of in its normal place.
        const int index = i < graph->count ? i : editor->front;
        const bool turn = i == graph->count || i != editor->front;
        if (index != NO_NODE && turn && graph->nodes[index].group == editor->inside) {
            const ImU32 normal_border = index == highlighted ? RGB(150, 170, 220) : RGB(72, 72, 86);
            show_box(list, editor, graph, index, u,
                editor->chosen[index] ? RGB(255, 255, 255) : normal_border);
            // A slider keeps the mouse until it is let go, and an open list reaches out of its box.
            const bool usable = ImGui_IsAnyItemActive() || ImGui_IsPopupOpen(NULL, ImGuiPopupFlags_AnyPopup)
                || (index == top && editor->source == NO_NODE && editor->dragged == NO_NODE && !editor->framing);
            // Of a group, this is about the eye of its result.
            const int shown = graph_result(graph, index);
            const Node before = graph->nodes[shown == NO_NODE ? index : shown];
            if (show_box_controls(editor, graph, index, box_corner(editor, index, u), u, usable)) {
                changed = true;
                if (shown != NO_NODE) {
                    editor_changed(editor, graph, shown, &before);
                }
            }
        }
    }
    if (editor->inside != NO_NODE) {
        show_ends(list, editor, graph, u);
    }
    ImGui_PopFont();
    show_way_out(editor, graph, normal);
    // The eye and the rows of Combine have a tooltip of their own.
    const bool resting = ImGui_IsWindowHovered(0) && !ImGui_IsAnyItemHovered() && !ImGui_IsAnyMouseDown()
        && editor->source == NO_NODE && !ImGui_IsPopupOpen(NULL, ImGuiPopupFlags_AnyPopup);
    show_node_tooltip(graph, resting ? find_node(editor, graph, under_mouse(editor, inside)) : NO_NODE);
    if (editor->framing) {
        const Point start = editor->frame_start, end = under_mouse(editor, inside);
        const ImVec2 low = on_screen(editor, (Point){SDL_min(start.x, end.x), SDL_min(start.y, end.y)}, u);
        const ImVec2 high = on_screen(editor, (Point){SDL_max(start.x, end.x), SDL_max(start.y, end.y)}, u);
        ImDrawList_AddRectFilled(list, low, high, IM_COL32(110, 160, 235, 40));
        ImDrawList_AddRect(list, low, high, IM_COL32(110, 160, 235, 255));
    }
    changed = show_attach_menu(editor, graph, list, u) || changed;
    if (editor->source != NO_NODE) {
        show_fitting_inputs(list, editor, graph, u);
        show_new_line(list, editor, graph, (ImVec2){corner.x + inside.x * normal, corner.y + inside.y * normal},
            u);
    } else if (ImGui_IsWindowHovered(0) && editor->dragged == NO_NODE && !editor->framing) {
        show_usable_dot(list, editor, graph, under_mouse(editor, inside), u);
    }
    show_message(list, editor, graph, (ImVec2){corner.x + 12 * normal, corner.y + height - 54 * normal}, u);
    ImDrawList_AddText(list, (ImVec2){corner.x + 12 * normal, corner.y + height - 28 * normal}, RGB(120, 120, 135),
        "Right-click: add    Wheel: zoom    Hold the wheel: move    Double-click: show all");
    // Escape closes a menu before the next frame, so by then it can't be asked whether there was one.
    editor->had_menu = ImGui_IsPopupOpen(NULL, ImGuiPopupFlags_AnyPopup);
    return changed;
}
