# M1 plan: a sword from a file to a PNG

Status: done. All 20 sessions are finished. See `05-m2-plan.md` for what comes next.

**Goal:** a command-line program reads a sword graph from a text file and writes a
good-looking 32x32 PNG. There is no interface yet.

**Pace:** one session a week, 2 hours each. 20 sessions, plus a few spare weeks for
pieces that need a second look: about 5 to 6 months.

**Size:** aim for 100 to 150 lines a session, tests included. If a piece grows
past that, it is split.

## Order of work

The sword is first built directly in code, without nodes or files. That answers the
biggest question, whether it can look good, by session 13 instead of session 20.

### Part A: a picture on disk

| # | Piece | What you can see | C ideas |
|---|---|---|---|
| 1 | Project setup and first test (pipeline piece 1) | A program builds and a test passes | Files, functions, compiling |
| 2 | Image in memory | A small image printed as text | Structs, pointers, allocating and freeing |
| 3 | PNG writer | **First picture opens on your PC** | Bytes, arrays, writing files |

### Part B: a sword outline

| # | Piece | What you can see | C ideas |
|---|---|---|---|
| 4 | Points, moving and rotating | Points printed before and after turning | Decimal numbers, passing structs |
| 5 | Shapes | A shape printed as text, inside and outside | Arrays with a length, loops |
| 6 | Shape to pixels | A clean rotated rectangle | Combining modules |
| 7 | Blade, guard, handle, pommel | Four separate silhouettes | Header files, shared code |
| 8 | Attach points and assembly | **A full sword silhouette** | Ownership: who frees what |

### Part C: making it look good

| # | Piece | What you can see | C ideas |
|---|---|---|---|
| 9 | Surface form | A picture of surface heights | Enums, switch |
| 10 | Shading from light | A grey shaded sword | Vectors, rounding |
| 11 | Materials and palette | **A coloured sword** | Lookup tables |
| 12 | Clean up and outline | A finished sword | Reading neighbours safely at edges |
| 13 | Art review | Several swords side by side | None: a decision session |

**Session 13 is a stop-or-go point.** We compare our swords with good hand-made
ones. If they aren't good enough, we keep improving Part C or rethink the approach
before building anything on top.

**Result: go.** Simple swords look good next to hand-made 32x32 ones from another
game. What the hand-made ones do better, to work on later: curved blades and guards,
surface details, even tips, guards without a braided pattern at 45 degrees, and an
outline colour that suits dark backgrounds.

### Part D: turning it into nodes

| # | Piece | What you can see | C ideas |
|---|---|---|---|
| 14 | Nodes and connections | A small graph printed as a list | Indexes instead of pointers |
| 15 | Running a graph in order | The running order printed; loops refused | Graph ordering |
| 16 | Sword steps as nodes | Same sword, now from a graph | Function pointers |
| 17 | Reading the file: words and numbers | The words found in a file, printed | Strings, safe parsing |
| 18 | Reading the file: building the graph | Clear error messages | Error handling |
| 19 | Command-line program | **File in, PNG out** | Program arguments |
| 20 | Seeds and final check | Ten different swords | Repeatable random numbers |

## A typical session

1. Read a short recap and what this piece does (10 minutes)
2. Run it and look at the result (15 minutes)
3. Read every line, using the explanation (60 minutes)
4. Ask questions, request changes, approve or not (35 minutes)

Not approving is normal. The piece is fixed and comes back the next session.

## Outside code

M1 uses only the C standard library. We write our own PNG writer: a simple version
without compression is short enough to review, and the files are small anyway.
Reading PNG files is harder and waits until the paint node in M3.

## M1 is done when

- A sword file produces a PNG that the owner would use in a game
- The same file and seed always give the same image
- A broken file gives a clear message instead of a crash
- All tests pass with memory checking on
- Every line has been reviewed and approved. **Not met:** from session 4 on, the owner
  checked results and explanations, not the code. Each pull request can still be read later.
