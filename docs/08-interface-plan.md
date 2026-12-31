# The interface

The owner wants the customizability of Godot with the simplicity of drawing in Aseprite. These pictures are the agreed
design. They are drawings, not the application.

![Normal work](pictures/design-work.png)
![The File menu and the export](pictures/design-export.png)
![Painting](pictures/design-paint.png)

## What was decided

- The **nodes** are largest, because they are the main thing. The **picture** is second, and large enough to draw in.
- When a Paint node is selected, the picture grows and gets the tools. With another node, it goes back.
- Settings are **only in the Inspector**, not in the nodes. A node shows a small picture of its result instead.
- All windows can be dragged, resized and hidden, as in Godot. **View** turns each one on and off.
- The picture can be zoomed. The timeline is below everything.
- **File** has New, Open, Save and Export. **Edit** has Undo and Redo.
- **Export** replaces "Save for game light". It also saves the shaded picture.
- The picture **and the animation** can show everything together or any single layer. Closed eyes count there too.
- **Help** has a document that can be searched, with a page for every node: what it does, what each setting means, how
  to use it, and one example with the picture before, the settings and the picture after. F1 or a right click on a
  node opens its page.

## Order of work

| # | Piece | What you can do |
|---|---|---|
| 62 | **Menu bar** | Find everything in File, Edit and View, with keys for the most important things |
| 63 | Export | Choose in one window what is saved |
| 64 | Windows | Drag, resize and hide every window, and get the first layout back |
| 65 | Inspector | See and change the settings of the selected node at the side |
| 66 | Small pictures | See in each node what it makes |
| 67 | Zoom and layers | Look closely at the picture, and at one layer, also while it plays |
| 68 | Painting | A large picture with tools as soon as a Paint node is selected |
| 69 | Help | Search the document, and press F1 for a node |
| 70 | Beginning | Start from an example, or from one of the last files |

All of these are done. Now the owner makes a game with it, and says what to change.
