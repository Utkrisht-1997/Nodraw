# Vision and scope

Status: draft 2. Project name: Nodraw.

Items marked **(proposed)** are suggestions that have not been agreed yet.

## 1. Vision

A free, open source desktop program for making game art by connecting nodes.
Someone who cannot draw can get a usable result. Someone who can draw can add
their own drawing at any point in the graph and let nodes do the repetitive work.

### Who it is for

| User | What they want |
|---|---|
| Game developer who can't draw | A usable sword without learning to draw one |
| Hobbyist artist | Faster shading, recolouring and variations |
| Professional artist | Many consistent variants from their own drawings |

When their needs conflict, the first user wins. The other two
already have good drawing tools; the first does not.

### What success looks like

The first version succeeds if a game developer who can't draw makes a sword
they would put in their own game, within 30 minutes of first opening the
program, without outside help.

## 2. Principles

1. **Art knowledge lives in the nodes.** Shading, outlines and palettes should
   look decent by default.
2. **Every object can be opened.** A "blade" node is a group of simpler nodes
   that the user can inspect and change.
3. **Nothing is destructive.** Any step can be changed later.
4. **Same graph, same result.** Randomness always comes from a visible seed.
5. **Pixel art is its own craft.** It is not a large image scaled down.
6. **No AI generation.** The program works fully offline.

## 3. First version

### Included

- Small, still items and props: weapons, potions, rocks, simple plants
- Canvas sizes from 16x16 to 128x128 **(proposed)**
- Node editor: add, connect, group, undo and redo
- Live preview, both zoomed in and at actual size
- Paint node: draw by hand, or import a PNG, and use it like any other node
- Manual shading: a shade brush paints "one step darker" or "one step lighter", so
  the shading survives a palette change; a colour brush paints exact colours
- Variations: change the seed and see a grid of results
- Save and open projects; export PNG
- Starter graphs, so nobody begins with an empty canvas
- Windows

### First set of nodes (proposed)

| Group | Nodes |
|---|---|
| Sources | Shape, curve, noise, paint, import image |
| Arrange | Move, rotate, scale, mirror, repeat, bend, taper |
| Parts | Surface, material, attach points, assemble |
| Combine | Join, cut, intersect, layer, mask |
| Pixel art | To pixels, shade from light, outline, palette, dither, clean up |
| Control | Number, random, colour, group |
| Objects | Blade, guard, handle, pommel, bottle, rock |
| Output | Preview, export |

### Later, in rough order

1. Tiles and tilesets
2. Animation and sprite sheets
3. Mac and Linux
4. Characters
5. Vector art, but only after the owner has made at least two games with pixel art
6. Digital painting, also only then
7. Android

### Not planned

- AI image generation
- Accounts, cloud storage or online collaboration
- Being a full replacement for a dedicated drawing program
- 3D modelling

## 4. Technical direction

- **Language:** C for all code we write.
- **Structure:** an engine with no knowledge of windows or buttons, and a
  separate desktop program that uses it. The engine can then be tested alone.
- **Connections carry objects:** stacks of layers. A layer is a shape plus its look:
  material, surface, palette and outline (see the plan for general nodes). Layers stay
  exact until Output draws them, which keeps vector art possible later.
- **Processing:** CPU first. Only nodes affected by a change are recalculated.
- **Window and input:** SDL3 **(proposed)**.
- **Interface:** Dear ImGui, a C++ library that our C code calls through generated files.
  Building Nodraw needs a C++ compiler too.

### Keeping C manageable

C does not catch memory mistakes, and the owner is new to it. From day one:

- Strict compiler warnings, treated as errors
- Automatic memory error checking in test builds
- A few simple memory rules used everywhere, written down
- Automated tests for every node, comparing output with a known-good image

### How we work

- Claude writes the code; the owner reviews it and asks questions.
- **No unreviewed code.** Every line we write, tests included, is read and approved
  by the owner before it is merged. Delays are acceptable; skipped reviews are not.
- The next piece is not written until the current one is approved, so reviews
  never pile up.
- Each piece fits one 2-hour weekly session.
- Outside libraries: the owner reviews why we use each one and all of our code that
  calls it, but not the library's own source code. Versions are fixed, so a
  library only changes when we choose to update it.
- Each change comes with a plain explanation of what it does, why, and any new C
  idea it introduces.
- Clear code is preferred over clever code, unless a measurement shows a need.

## 5. Risks

| Risk | Cheapest test |
|---|---|
| Results look bad even with good nodes | Design a sword graph on paper, then build only that |
| Graphs are too complex for beginners | Show the paper graph to a few game developers |
| Existing tools already solve this | Try Pixel Composer and list what is hard for a non-artist |
| The interface takes over the project | Build a small throwaway node editor before committing |
| Scope is too large for one person's free time | Each milestone must be useful by itself |

## 6. Milestones

| | Milestone | Done when |
|---|---|---|
| M0 | Paper test | The sword graph is designed; judging it moves to M1 and M2 |
| M1 | Engine proof | A sword graph written in a file produces a good PNG |
| M2 | Interface proof | Nodes can be connected on screen with a live preview |
| M3 | Usable tool | Save, undo, paint node, manual shading and export all work |
| M4 | First release | Starter graphs and variations work; new users pass the 30-minute test |

M2 ends with a **shape playground**: drag a shape's corners with the mouse, watch
the pixels change live, and see whether the mouse is inside or outside. It lets the
owner test shapes by hand. All steps are in `05-m2-plan.md`.

M1 comes before any interface work on purpose. If the engine can't make a good
sword, the interface doesn't matter.

## 7. Open questions

1. **Paint over changing input.** If a user paints on top of a generated sword
   and then makes the sword longer, what happens to the paint? Proposal: it
   stays at the same pixels, and the program warns that the input has changed.

## 8. Decisions

| Date | Decision | Reason |
|---|---|---|
| 2026-12-29 | Desktop first, starting with Windows | Main platform; Mac, Linux and Android follow |
| 2026-12-29 | Pixel art first | Smallest useful starting point |
| 2026-12-29 | Start with small items | Simpler than tiles, characters or animation |
| 2026-12-29 | Hand drawing allowed as a node | Useful to amateurs and professionals |
| 2026-12-29 | No AI | Owner's choice |
| 2026-12-29 | Open source | Owner's choice |
| 2026-12-29 | Written in C | Speed and low-level control |
| 2026-12-29 | Users who can't draw come first when needs conflict | They have the fewest good tools today |
| 2026-12-29 | First release goal: a usable sword in 30 minutes | Clear and testable |
| 2026-12-29 | GPL version 3 or later for the program | Anyone may modify it, but versions they distribute must be open source too. Selling is allowed on those terms |
| 2026-12-29 | CC0 (no restrictions) for starter graphs and palettes (proposed) | Exported art may contain parts of them |
| 2026-12-31 | CC0 for the Godot shader | It becomes a part of the game, and under the GPL a closed game could not use it |
| 2026-12-29 | Art made with the program may be used commercially | Users must be able to sell their games |
| 2026-12-29 | Claude writes, owner reviews | The project is also for learning C |
| 2026-12-29 | Every line we write is reviewed before merging | Owner would rather have delays than unreviewed code |
| 2026-12-29 | Plan around 2 hours a week | Owner's available time; first release in roughly 2 to 3 years |
| 2026-12-29 | Go ahead with the node system | Our simple swords hold up next to hand-made ones (M1, session 13) |
| 2026-12-29 | Shading and colouring are separate nodes | Leaves room for manual shading between them |
| 2026-12-29 | Owner feedback comes once the node editor works | It needs nodes on the screen, not text files |
| 2026-12-29 | From M2, pieces are checked by using the program, not by running tests | Clearer and more fun; the tests still run on GitHub |
| 2026-12-29 | Pull requests stay small | The owner can read them one by one later |
| 2026-12-29 | Dear ImGui for buttons and sliders, not Nuklear | They look alike, but it keeps text sharp when zooming and lets users type exact numbers |
