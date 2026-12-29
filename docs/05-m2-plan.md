# M2 plan: nodes on the screen

Status: draft 1, for review.

**Goal:** a window in which you connect nodes with the mouse and see the sword
change while you do it.

**Pace:** one session a week, 2 hours each. 17 sessions, plus spare weeks for pieces
that need a second look: about 4 to 6 months. In M1, many sessions needed two or
more pull requests, and the same is likely here.

**Size:** as before, about 150 lines for each pull request.

## Order of work

### Part A: a window

| # | Piece | What you can see | New ideas |
|---|---|---|---|
| 21 | SDL3 and an empty window | **A Nodraw window opens and closes** | Using outside code, the event loop |
| 22 | A picture in the window | Your sword, large and with sharp pixels | Textures, freeing in the right order |

### Part B: the shape playground

| # | Piece | What you can see | New ideas |
|---|---|---|---|
| 23 | A shape and the mouse | A shape's outline and pixels; its colour shows whether the mouse is inside | Screen and shape coordinates |
| 24 | Dragging corners | The pixels change while you drag | Keeping track of what the mouse is doing |
| 25 | Adding and removing corners | You build your own shape | Changing an array in the middle |

### Part C: buttons and sliders

| # | Piece | What you can see | New ideas |
|---|---|---|---|
| 26 | Library trial | Two small test programs to try out | None: a decision session |
| 27 | The chosen library in our window | A first button and slider | Drawing an interface again for every frame |
| 28 | A live sword | **Open a sword file and change it with sliders** | Connecting the engine to the interface |

### Part D: the node editor

| # | Piece | What you can see | New ideas |
|---|---|---|---|
| 29 | Nodes as boxes | All nodes of a sword file, neatly placed | Drawing our own controls |
| 30 | Moving around | Drag nodes, move the view and zoom | Two sets of coordinates |
| 31 | Showing connections | Lines between the nodes | Curves |
| 32 | Connecting with the mouse | **Drag a line from node to node**; wrong ones are refused | Reusing the engine's rules |
| 33 | Adding and deleting nodes | Build a sword from an empty window | Removing from an array others refer to |
| 34 | Settings inside nodes | Sliders in each node, with a live picture | Combining parts C and D |
| 35 | Looking at any node | Click a node to see its result | Pictures of things that aren't images |
| 36 | Ranges and a "new sword" button | Every click gives another sword | Ranges stored in the graph |
| 37 | Trial by the owner | You make swords without help | None: feedback and a decision |

**Session 37 is the next stop-or-go point, and the moment for the owner's feedback.**
Is it pleasant to use? What is missing? Only then do we plan M3.

## Outside code

| | Needed from | Licence | Written in |
|---|---|---|---|
| SDL3: window, mouse, keyboard, drawing | Session 21 | zlib | C |
| Dear ImGui **or** Nuklear: buttons and sliders | Session 27 | MIT, or MIT / public domain | C++ / C |

All of these licences allow use in a GPL program.

- The version is fixed, and CMake downloads it and checks that it is unchanged.
- The first build after adding one takes a few minutes longer.
- They become part of `nodraw.exe`, so users still download a single program.
- The owner reviews why and how we use them, not their own code.

### Why a trial for the second one?

| | Dear ImGui | Nuklear |
|---|---|---|
| For | Very widely used, looks good, updated often | Written in C, like Nodraw; a single file |
| Against | Written in C++; from C it needs a translation layer made by others | Fewer people use it, plainer look |

The first plan proposed Dear ImGui. Nuklear deserves a look because everything we
write is in C. In session 26 the owner tries the same small screen made with both.
These test programs are thrown away and don't need a review.

## How it is built

- **The engine doesn't change its nature.** It still knows nothing about windows. The
  interface is a separate part that uses it.
- **Decisions are kept apart from drawing.** "Which corner is under the mouse?" is an
  ordinary function with ordinary tests. Only the drawing itself is checked by eye.
- **The command-line program stays.** It is useful for making many pictures at once,
  and for our tests.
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
