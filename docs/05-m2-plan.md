# M2 plan: nodes on the screen

Status: draft 1, for review.

**Goal:** a window in which you connect nodes with the mouse and see the sword
change while you do it.

**Size:** as before, about 150 lines for each pull request, so that each one can be
read on its own, now or later. Most sessions will need two or more.

## How each piece is checked

The owner checks a piece by **doing something in Nodraw itself**, such as dragging a
node or moving a slider. Every pull request has a short list of things to try and what
should happen.

The automatic tests stay, but the owner doesn't need to run them. GitHub runs them for
every pull request. If a piece can't be seen in the program, its pull request says so.

## Order of work

### Part A: a window

| # | Piece | What you can do | New ideas |
|---|---|---|---|
| 21 | SDL3 and an empty window | **Open and close a Nodraw window** | Using outside code, the event loop |
| 22 | A picture in the window | See your sword, large and with sharp pixels | Textures, freeing in the right order |

### Part B: buttons and sliders

| # | Piece | What you can do | New ideas |
|---|---|---|---|
| 23 | Library trial | Look at pictures of the same screen made with two libraries, and choose | None: a decision |
| 24 | The chosen library in our window | Click a first button and move a slider | Drawing an interface again for every frame |
| 25 | A live sword | **Open a sword file and change it with sliders** | Connecting the engine to the interface |

### Part C: the node editor

| # | Piece | What you can do | New ideas |
|---|---|---|---|
| 26 | Nodes as boxes | See all nodes of a sword file, neatly placed | Drawing our own controls |
| 27 | Moving around | Drag nodes, move the view and zoom | Two sets of coordinates |
| 28 | Showing connections | See the lines between the nodes | Curves |
| 29 | Connecting with the mouse | **Drag a line from node to node**; wrong ones are refused | Reusing the engine's rules |
| 30 | Adding and deleting nodes | Build a sword from an empty window | Removing from an array others refer to |
| 31 | Settings inside nodes | Move sliders in each node and watch the picture | Combining parts B and C |
| 32 | Looking at any node | Click a node to see its result | Pictures of things that aren't images |
| 33 | Ranges and a "new sword" button | Click for another sword | Ranges stored in the graph |
| 34 | Trial by the owner | Make swords without help | None: feedback and a decision |

**Session 34 is the next stop-or-go point, and the moment for the owner's feedback.**
Is it pleasant to use? What is missing? The feedback decides what comes next.

### Part D: the shape playground

| # | Piece | What you can do | New ideas |
|---|---|---|---|
| 35 | A shape and the mouse | See whether the mouse is inside a shape | Screen and shape coordinates |
| 36 | Dragging corners | Change a shape and watch its pixels | Keeping track of what the mouse is doing |
| 37 | Adding and removing corners | Build your own shape | Changing an array in the middle |

It comes after the nodes, because those are what the owner needs for proper feedback.

## Outside code

| | Needed from | Licence | Written in |
|---|---|---|---|
| SDL3: window, mouse, keyboard, drawing | Session 21 | zlib | C |
| Dear ImGui: buttons and sliders | Session 24 | MIT | C++ |
| Roboto Medium: the font, included in Dear ImGui's download | Session 24 | Apache 2.0 | - |

All of these licences allow use in a GPL program. The first release with a window must
include their texts.

- The version is fixed, and CMake downloads it and checks that it is unchanged.
- The first build after adding one takes a few minutes longer.
- They become part of `nodraw-desktop.exe`, so users don't have to install them.

### Why a trial for the second one?

| | Dear ImGui | Nuklear |
|---|---|---|
| For | Very widely used, looks good, updated often | Written in C, like Nodraw; a single file |
| Against | Written in C++; from C it needs a translation layer made by others | Fewer people use it, plainer look |

The first plan proposed Dear ImGui. Nuklear deserves a look because everything we
write is in C. In session 23, Claude makes the same small screen with both, and the
owner chooses from the pictures. These test programs are thrown away.

**Result: Dear ImGui.** The two looked almost the same. It keeps text sharp when zooming,
and Ctrl+click on a slider lets you type an exact number.

## How it is built

- **The engine doesn't change its nature.** It still knows nothing about windows. The
  interface is a separate part that uses it.
- **Decisions are kept apart from drawing.** "Which corner is under the mouse?" is an
  ordinary function with an automatic test. How it looks and feels is checked by eye.
- **The command-line program stays,** as `nodraw.exe`. It is useful for making many
  pictures at once, and for our tests. The window is a second program, because Windows
  decides for each program whether it opens with a text console.
- **The picture is made again after every change.** At 32x32 this should be fast
  enough. We only make it smarter if a measurement shows that it is slow.

## Not in M2

Saving from the window, undo, painting and manual shading. These are M3. Until then
the window can open sword files, but changes are lost when it closes.

## M2 is done when

- A sword can be built from an empty window with the mouse alone
- The picture changes while a slider moves, without a noticeable delay
- Connections that make no sense are refused, and the user can see why
- All tests pass with memory checking on
- The owner has used it and given feedback
