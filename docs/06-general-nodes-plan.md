# Plan: general nodes and layers

Status: draft 1, for review.

**Goal:** make any small item, not only swords. Basic shapes are combined into objects
with layers, and a group of nodes can become a new node.

This is principle 2 of the vision: every object can be opened, and a blade is a group of
simpler nodes. Until now the sword parts were fixed in the code.

## What was decided

| Question | Decision |
|---|---|
| What travels between nodes? | Objects. Almost any node can be connected to any other |
| How are parts put together? | Combine takes any number of objects. It replaces Assemble |
| Where does each one go? | A free position, or attached to another object, plus an offset |
| What does a node change? | Only the layers that flow through it |
| Can layers be seen before they are combined? | Yes, with a view of all layers or only the visible ones |
| Can materials and surfaces be changed? | Yes: more built-in materials, own colours, and own surfaces drawn as a curve |
| Can layers be saved separately? | Yes, each one as its own picture |
| Can a game engine light the art itself? | Yes. Saving can add pictures with the surface, the height and the material, so that light and shadow follow the lamp |
| Where is the size of the picture set? | In Output. It is the same for every view, and what doesn't fit is cut off |
| How is something coloured? | With Colorize, one node for everything: an existing palette, or custom with one colour and its shades |
| What are layers for? | Order and complex shapes now, animating each layer later |
| What is a layer? | Every shape is one. A Layer node turns everything that flows into it into one layer instead |
| How are nodes told apart? | Every node has its own name inside of its box, which can be changed. A Layer node names its layer |

## Objects and layers

An **object is a stack of layers**. A layer is a shape with its own look: what it is made
of, how it bulges, its palette and its outline.

- A Rectangle node makes an object with one layer.
- Combine puts objects on top of each other. Each one becomes a layer.
- **A Layer node makes one layer out of everything that flows into it**, such as a hat out
  of a brim and a top. It doesn't change the picture. If a shape goes through more than one
  Layer node, the last one counts. A shape that goes through none is its own layer.
- A shape can also become several layers: one Ellipse with five Layer nodes after it gives
  five petals that can move on their own.
- A layer can be a stack itself, like a folder in a drawing program. So a sword with four
  layers can be one layer of a picture with a shield.

**A node before Combine changes one layer. A node after Combine changes the whole stack.**

```
Rectangle --> Rotate ---+
                        +--> Combine --> Outline --> Output
Ellipse --> Colorize ---+
```

Only the rectangle is turned, and only the ellipse gets the other colours. The outline
goes around both.

### Seeing all layers without combining them

A switch above the picture chooses what it shows:

| View | The picture shows |
|---|---|
| **Output** | What is connected to Output, as today |
| **All layers** | Every object that isn't connected to anything yet, and what is connected to Output, on top of each other |
| **Separate layers** | The same objects and layers side by side, each in its own small picture with its name |

- Every box has an **eye** in its title. A closed eye hides the box in the last two views.
- Every object is drawn where it is: Move changes its place, also before Combine.
- The object that was added last is in front. Combine decides the final order.
- The view only helps while working. It changes no connections, and the finished picture
  is always what reaches Output.

### Saving layers separately

Saving gives a choice: the finished picture, or one PNG for every layer.

- All of them have the size of the canvas, and each layer stays in its place. Put on top
  of each other in a game engine, they give the finished picture again.
- The files are numbered from back to front and named after the layer, such as
  `sword_1_blade.png`.
- A layer that is a stack itself is saved as one picture.
- What is hidden by a closed eye is missing in every saved picture, so you save what you see.
- Pixels are the same as in the finished picture. An outline around the whole stack
  belongs to no single layer, so it gets a file of its own.

### Saving pictures for the light of a game engine

The finished picture already has light in it. If a game engine adds its own, the art is lit
twice. So saving can add four more pictures, for the finished picture or for every layer.
**The goal:** the art feels solid in a game. When a lamp moves or a sword is tilted, the
bright and dark sides change, and so does the shadow.

| Picture | What each pixel says | What the engine does with it |
|---|---|---|
| **Colour without light** | The base colour of the material | Adds its own light |
| **Normal map** | Which way the surface faces, written as a colour | Lights the side that faces a lamp |
| **Height map** | How far it sticks out towards the viewer | Finds what is in the way of a lamp: the guard throws a shadow on the blade, and the sword on the ground |
| **Material map** | How metallic and how shiny it is | Makes steel glint, but not leather |

- It is a choice when saving, because many pixel art games don't use such light.
- All pictures have the same size, and every pixel is in the same place.
- The normal map comes from the same surfaces as the shading, also from your own curves.
- The outline has no surface. It faces the viewer and is not shiny.
- The light of an engine is usually smooth. It only keeps the four shades of pixel art if
  the game uses a shader for that.
- The shadows of session 42g are left out of these pictures, because the engine makes its own.
- The height adds up through the layers: a layer in front starts higher than the one behind
  it. How thick a layer is becomes a setting, with a start value that looks right.
- Engines read a normal map by themselves, but not a height map. So Nodraw comes with a
  **small shader for Godot** that makes the shadows, and an example scene with a lamp that
  can be moved. Unity can follow later.
- It stays a flat picture. The sword can turn like the hand of a clock, but it can't show
  its back or its edge.
- Engines expect different things, such as which way is up in a normal map. This is checked
  for Godot and Unity first, before the format is fixed.
- How metallic and shiny each material is, is decided in that session. For a material of
  your own, it becomes a setting.

### What this changes for Shade, Color and Outline

Today they work on the finished picture, so they can't change a single layer. In the new
system, they give a layer its look, and **Output draws everything at the end**.

| Today | New |
|---|---|
| Shade makes shaded pixels, with a canvas size | Optional: changes the light for its layers. The canvas size moves to Output |
| Palette is connected to Color | One node, **Colorize**, that the object flows through. It has a palette, or a colour of your own |
| Outline changes the finished picture | Outline goes around the layers that flow through it |

A new graph therefore needs fewer boxes: the parts, Combine, Rotate, Outline and Output.

## Materials and surfaces

Today they are fixed for each sword part. In the new system, a **Material** node gives
them to the layers that flow through it. A new shape has a default look, so that it is
shaded from the start.

| | Decides | Built in | Your own |
|---|---|---|---|
| **Material** | Which colours are used: four shades, from dark to bright | Steel, gold, leather, wood, stone, glass, cloth, leaf | Pick one colour, and Nodraw makes the four shades. Each shade can be changed |
| **Surface** | How bright each pixel is | Flat, round, ridge, bevel | A curve whose points can be dragged |

- The last Colorize counts. After Combine, it also replaces a colour of your own.
- Glass has the colours of glass, but isn't see-through at first.
- The curve says how high the surface is at each distance from the edge. The built-in
  surfaces are such curves too, and one of them is always the starting point.
- The curve is the same all around the shape. A single dent or scratch needs another
  layer, or manual shading, which is part of M3.
- With "Make a node", a material and a surface can become a node with its own name, such
  as "Rusty iron".
- Textures, such as wood grain, are not part of this plan.

## The nodes

| Group | Nodes | Main settings |
|---|---|---|
| Shapes | Rectangle, Ellipse, Polygon | Size; number of corners; thickness of a hollow one |
| Change | Move, Center, Rotate, Scale, Mirror, Taper, Axis | How far, how much, which side |
| Look | Material, Edges, Colorize, Outline, Shade | Material or own colour; surface or own curve |
| Together | Combine, Cut | Position, attachment, order and visibility of each layer |
| End | Output | Canvas size |

Combine always has one free dot at the end. Connecting something adds the next one.

**Attaching:** in Combine, an object can be above, below, left or right of another one,
or on its middle. If the blade gets longer, the guard moves along. Shading continues from
one attached part into the next, as in today's sword.

## Make a node

Several boxes become one. It can be used again and again, and each use can be different.

- Drag a frame around the boxes, right-click, and choose **Make a node**. Inputs that are
  used by the boxes but come from outside become the dots of the new one.
- Any setting inside can be shown on the box.
- The box can be opened, to see and change what is inside.
- **A change inside stays on that one box.** While it is open, there is a checkbox,
  **Modify the original**, which starts unticked. If it is ticked, a change goes to every
  box that was made from the same original.
- The checkbox says how many boxes use the original, so that nobody changes them by accident.
- A new one from the menu starts like the original.
- **Every box has names of its own.** Two boxes can both contain a `Bite`. If a box is taken
  apart, a name that is already used outside gets a number.
- If the original changes, a box with its own changes keeps them, and gets everything else
  that is new.

## Order of work

| # | Piece | What you can do |
|---|---|---|
| 32 | Objects made of layers | Connect a Blade straight to Output. The sword looks the same as before |
| 33 | Basic shapes and materials | **Make a round golden shield from one Ellipse**, or give it a colour of your own |
| 34 | Move, Scale, Mirror and Taper | Turn a rectangle into a blade |
| 35 | Viewing all layers | **See all your shapes before you combine them**, together or side by side, and hide some |
| 36 | Combine | Put any number of shapes together, change their order and hide one |
| 37 | Attaching | Make a part longer, and the others follow |
| 37b | Names and layers | Give every node its own name, and choose with a Layer node what one layer is |
| 38 | A look for each layer | Give one layer its own palette or outline, a surface with your own curve, or light from another side |
| 39 | Cut | **Make an axe:** cut a bite out of a round head |
| 40 | Make a node | Select boxes, turn them into one, choose its settings, and open it again |
| 41 | The sword from general nodes | Open the Blade box and see how it is made. The old sword parts and Assemble are gone |
| 42 | Save and open | Close Nodraw and continue the next day |
| 42b | **Feedback by the owner** | Make a few things, and say what should change: node settings, a Center node, and everything else |
| 42c | Undo and redo | Take back a mistake |
| 42d | An empty picture | Start without the sword. **Keep surface** and **Keep material** are the new names of "Same surface" and "Same material" |
| 42e | Plain colour | A choice in Colorize: one colour everywhere, without light |
| 42f | One light for several shapes: **Together** in Shade | Shade the leaves of a tree as one crown, or anything between that and single shapes |
| 42g | Shadows inside the picture: **Shadows** in Shade | The leaves throw a shadow on the trunk, and it moves with Light |
| 42h | Center, and shifting an attached object | Put an object in the middle. Move an attached one sideways without a Move node |
| 42i | Hollow shapes, and which edges bend | A ring or a frame. A trunk that isn't dark where it stands on the ground |
| 42j | Axis | Mirror across any line, see that line in the picture, share one point between several Rotate nodes, and turn around it with **Rotate 3D** |
| 43 | Save pictures | Save the finished picture, **or every layer as its own picture** |
| 44 | Light in a game | **Move a lamp around your sword in Godot 4**, tilt it, and see light and shadow follow |
| 45 | **Trial by the owner** | Make something that is not a sword, without help |

Sessions 42c to 42j come from the owner's feedback in 42b.

Most of them need two to four pull requests of the usual size. Session 44 needs about six:
one for each of the four pictures, the shader, and the example scene.

The owner has left out session 45. What follows is in [07-plan-to-ui-design.md](07-plan-to-ui-design.md).

## After the trial

These pieces were planned before, and move behind the trial. Any of them can come earlier
if it is missed:

- Looking at the result of a node in the middle of a chain
- Ranges and the "new sword" button
- Palettes of your own: change single colours of a palette, for each material
- A custom surface that starts from the surface you had, and keeps a curve you already changed
- The word "Height" at the curve of a custom surface
- The shape playground: dragging the corners of a Polygon with the mouse
- Animation, where each layer moves on its own

From the owner's feedback, also after the trial, in this order:

1. **Noise:** random patches from a seed, for colours or rough edges. For tiles, it continues without a seam
2. **Curve:** a Bezier curve as a line or a filled shape. Its points are dragged in the picture, together with
   the shape playground
3. **Tilemap:** makes a tileset for Godot 4 from a tile and its borders, with all corners. Every side can have its own
   border. If there is only one, it is used for all sides
4. **The design of the interface**, after all features and before the test with new users

## How we stay safe

- **Today's sword is the test.** Until session 41, the starting sword must keep the same
  pixels after every pull request. If one has to change, its pull request says why.
- The old nodes stay until the new ones can replace them, so there is always a working
  program.
- Two example files are the only saved graphs so far. They are converted in session 41.

## Still open

| Question | Proposal | Decide before |
|---|---|---|
| Should the canvas grow if the object doesn't fit? | The size is fixed for now. Growing can become a choice in Output | After the trial |
| Can a node after Combine change just one layer? | Not at first. Put the node before Combine | Session 45 |
| Can a node that was made be used in other files? | Later. First only inside the same file | After the trial |
