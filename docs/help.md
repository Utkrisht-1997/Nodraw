# Help

This is the document from the **Help** menu of Nodraw. There, every example also shows its pictures.

## First steps

Nodraw makes a picture out of nodes. Each node does one small thing: it makes a shape, turns it, or gives it a color. A line takes the result of one node to the next one, from left to right. What reaches the Output node is your picture.

1. Choose File > New.
2. Right-click on the empty area of the nodes, and choose Shapes > Ellipse. A new node appears.
3. Drag from the green dot at its right to the dot of Output. The picture shows your shape.
4. Click on the node. The Inspector at the right shows its settings. Drag Width and Height. For light and shadow, choose Round at Surface.
5. Add Look > Colorize or Look > Material, and connect it between the two others. For your own color, choose Custom at Palette.
6. Add another shape, and put both together with Place > Combine.
7. Finish with Look > Outline, just before Output.

You can't break anything. Ctrl+Z takes back whatever you did. If something isn't connected, a line of text below the nodes says so.

The easiest way to learn is to choose something under File > New from an example, and to change it.

## Mouse and keys

| Where | What |
|---|---|
| Right click on the empty area | Add a node |
| Right click on a node | Its menu |
| Rest on a node | See its name and its kind |
| Drag from a dot | Connect two nodes. Let go in the empty area to take a line off |
| Drag on the empty area | Select several nodes |
| Double click on the name of a node, or F2 | Rename it |
| Double click on a node made of others | Look inside. Escape goes out again |
| Double click on the empty area | Show all nodes |
| Wheel | Zoom, for the nodes and the picture |
| Hold the wheel and move | Move the nodes or the picture |
| Drag a number in the Inspector to the left or right | Make it smaller or larger |
| Click on a number | Type it |
| Delete | Delete the selected nodes |
| F1 | Help for the selected node |
| Ctrl+N, Ctrl+O, Ctrl+S | New, open, save. The last files are under File > Open recent |
| Ctrl+I | Put another drawing into this one, as a node |
| Ctrl+Shift+S | Save as another file |
| Ctrl+E | Export |
| Ctrl+Z, Ctrl+Y | Undo, redo |

## Windows

Nodes, Picture, Inspector, Animation, Palette, Variations and Help are windows. Drag the border between two of them to change their size. Drag the name of one to take it out, and let it go on one of the blue squares to put it somewhere else.

The menu View opens and closes each of them. If you got lost, choose View > Reset the windows.

Animation only appears if your drawing has more than one frame. While a Paint node is selected, the picture is larger. Escape ends that.

## What the picture shows

The list below the picture decides what you see. It counts for the animation too.

| Choice | What you see |
|---|---|
| Finished picture | What reaches Output |
| Only the selected node | What the node gives that you clicked on |
| Everything, also unconnected | All results, also those that don't reach Output yet |
| All layers side by side | Each layer in its own picture |
| One layer | Only this one, at its place |

A layer is a shape, or what comes out of a Layer node. The eye in a node hides something without changing the place of anything else. What is hidden is missing in the picture, in the layers, and in everything you export.

## Your own nodes

Select several nodes, right-click on one of them, and choose Make a node. They become a single node. Double-click on it to look inside.

Inside, right-click on a node and choose Show outside. Tick a setting, and it also appears in the Inspector when the node is closed. So a sword can have a single setting for the length of its blade.

Your node is also in the menu of the right click, under My nodes, so you can use it again. Every copy can have its own settings. What you change inside stays in this one, unless you tick Modify the original.

File > Import as a node puts a whole drawing into this one. So you can draw a tree, a house and a mountain on their own, and put them together later. Connect the new node to a Move, and that one to a Combine. You can also drag the file into the window, or right-click and choose My nodes > From another drawing.

When you have changed the file of the tree, right-click on its node and choose Update from tree.txt. Everything inside is replaced, and the lines stay. If there are more nodes from that file, Nodraw asks whether it should update all of them. It doesn't happen on its own, so an old picture never changes without you. Replace with a drawing takes another file.

A drawing has room for 1000 nodes, and those inside of imported ones count too.

If you need the same tree several times, connect its node to several Move nodes. Double-click on it to change something inside. Take apart makes single nodes of it again.

## Animation

Choose the Output node, and give Frames more than 1. The Animation window appears.

1. Click on the first frame, and set everything as it should be there. Record must be ticked.
2. Click on another frame, and change a setting. Nodraw makes a key there, which is a red mark. The setting is red in the Inspector.
3. Press Play. Nodraw makes everything in between.

Right-click on a frame for its menu. Smooth, Even speed and Jump say how the setting goes on to the next key. You can also copy a frame to another one, or remove keys. If a node is selected, all this is only about its keys.

Without the tick at Record, a setting that has no key yet stays without one. Then your change counts for all frames.

For arms and legs, use Bend for the elbow or the knee, and Rotate for the shoulder or the hip.

## Palette

Open the window with View > Palette. It has three tabs.

Palettes shows some with the shades of one thing, such as Leaf, Gold or Skin. Select a Colorize node, and click on one to use it there. The same list is in the Inspector.

To make your own, open New palette. Choose the Color, and add as many light and dark shades as you like. Nodraw makes them from the Color, unless you choose them too. Write a name, and click on Keep. It is then there in all of your drawings. The same name again replaces the old one. Right-click on one of yours to remove it. Drawings that use it keep their colors.

Materials shows some with their colors and their surface. Select a Material node, and click on one to use it there. Without the tick at With its surface, only the colors and the shine change. To make your own, open New material, choose everything as in the Inspector, write a name, and click on Keep.

Colors is about the whole picture. It is a list of colors, and the picture only uses these. That makes different drawings fit together. Without the tick at The picture has only these, the list is only there to choose from, and the shades that Nodraw makes stay as they are.

Click on one of the ready ones to use it. You can change it afterwards: click on a color for another one, right-click on it to remove it, or add one with Add color. To keep them for all of your drawings, write a name below My colors, and click on Keep.

When you click on a color in the Inspector, you can choose one of these. For any other color, take away the tick at Only colors of the palette.

Open takes a .hex file with colors, for example from the website Lospec. Save makes such a file. From picture makes a list of all colors that are in the picture now. Remove all allows every color again.

## Variations

One drawing can give hundreds of different ones.

Right-click on a node, choose Vary, and tick the settings that may be different. Give each of them a range. Such a setting is green in the Inspector. Then open View > Variations.

You see many pictures at once. Click on one to take it: its values become those of your drawing. Other ones shows the next, and Save all saves them as files.

## Export for a game

File > Export saves everything you tick into a folder.

| What | For what |
|---|---|
| Shaded picture | The picture as you see it. For every engine |
| Colors, directions, heights, shine, all shades | For Godot 4, so that the lamps of your game light the picture |
| Scene for Godot | A ready scene with all of these. Drag it into your own |

For an animation, all frames are next to each other in one file. For a tileset, a panel or a font, there is a ready file for Godot too.

The picture in Godot has the same colors as here, however many shades an object has, and also with checkered edges. The lamps of your game only choose which shade each pixel has. To see it exactly as here, set the Color of the CanvasModulate to black, and give a DirectionalLight2D an Energy of 1, a Rotation of -45 and a Height of 0.41.

If the lamps of your game do the light, the shading from Nodraw isn't in the picture for the colors, so nothing is lit twice. File > Export layers saves each layer as its own file.

Everything you draw with Nodraw is yours, also for games that you sell.

## Rectangle

A box. Use it for walls, planks, blades, trunks and everything else with straight edges.

| Setting | What it does |
|---|---|
| Width, Height | The size in pixels |
| Thickness | At full, it is filled. With a number, it is a frame that is as thick as this |
| Surface | Flat has one even color. Round has light and shadow, as if it was a ball or a tube. A Material after it can change that |

```
box = Rectangle width 22 height 14
```

## Ellipse

A circle or an oval. Use it for heads, stones, leaves, coins and wheels.

| Setting | What it does |
|---|---|
| Width, Height | The size in pixels. If both are the same, it is a circle |
| Thickness | At full, it is filled. With a number, it is a ring that is as thick as this |
| Surface | Flat has one even color. Round has light and shadow, as if it was a ball or a tube. A Material after it can change that |

```
ring = Ellipse width 24 height 24 thickness 4
```

## Polygon

A shape with 3 to 12 corners, or a star. Use it for gems, roofs, spikes and stars.

| Setting | What it does |
|---|---|
| Width, Height | The size in pixels |
| Corners | How many corners it has. For a star, how many tips |
| Star | At 0, it has straight sides. The higher, the deeper it goes in between the tips |
| Thickness | At full, it is filled. With a number, it is only a frame |
| Surface | Flat has one even color. Round has light and shadow, as if it was a ball or a tube. A Material after it can change that |

```
star = Polygon width 28 height 28 corners 5 star 0.5
```

## Curve

A line or a shape that you form with points. Use it for hair, tails, ropes, capes, and everything that no other shape has.

When you select it, its points appear in the picture. Drag them. Right-click on the line to add a point, and on a point to remove it or to make it a sharp corner.

| Setting | What it does |
|---|---|
| Kind | Line has round ends. Line with flat ends is cut off straight. Filled fills what the points go around |
| Smooth | At 0%, there is a straight line from point to point. At 100%, it is round |
| Thickness | At full, it is filled. With a number, only the border stays |
| Width | How wide the line is where it begins. Only for the lines |
| End width | How wide it is at the other end. Pointed makes a tip. Only for the lines |
| Surface | Flat has one even color. Round has light and shadow, as if it was a ball or a tube. A Material after it can change that |

```
tail = Curve width 8 end_width 0
points tail -11 9 -2 10 4 2 1 -7 9 -11
```

## Text

Letters, for a title or a sign. They are a shape as any other, so they can have a material, an outline or a gradient.

It has one line and the letters of English. For a second line, use another Text node and Combine.

| Setting | What it does |
|---|---|
| Text | What is written |
| Size | How large it is. Each step makes every pixel of the letters larger |
| Spacing | How many pixels are between two letters |

```
word = Text size 2
write word "Hi!"
```

## Paint

Single pixels that you paint yourself, for what no shape can do: a face, a scratch, a pattern. It goes on like any other shape, so it can move, bend or get light.

A new one is shown alone. The finished picture comes back when you select another node. If you want to see it while you paint, choose it in the list below the picture.

When you select it, the picture gets larger and has tools at its left. The colors are below it.

| Tool | Key | What it does |
|---|---|---|
| Pencil | B | Paints |
| Straight line | Shift + click | Goes from the last pixel to this one. You see the line before you click. The eraser can do it too |
| Eraser | E | Takes pixels away. Press E again to go back to the pencil |
| Fill | G | Gives a whole area the color |
| Pick color | I | Takes the color from the picture. A right click always does that |
| Size | Ctrl + wheel | How many pixels wide the pencil and the eraser are |
| Mirror | | Does the same on the other side, for faces |
| Open PNG | | Takes a picture that you have already |

| Setting | What it does |
|---|---|
| Colors | As painted keeps your colors exactly. With light puts light and shadow on them, as on every other shape |

```
painting 1 -7 -6 14 2 -1 3 13124658 4 -1 3 13124658 3 -1 5 13124658 2 -1 5 13124658 1 -1 2 13124658 2 16748450 11 13124658 2 16748450 12 13124658 1 16748450 26 13124658 1 -1 12 13124658 3 -1 10 13124658 5 -1 8 13124658 7 -1 6 13124658 9 -1 4 13124658 11 -1 2 13124658 6 -1
heart = Paint colors With_light painting 1
```

## Combine

Puts several things into one picture. The lowest one in the list is in front.

After you connect something, another free dot appears. Drag a name up or down to change the order. The eye next to a name hides it. Right-click on a name to attach it to another one: a hat that is above a head stays there, whatever size the head has.

What comes before Combine only changes one part. What comes after it changes all of them together.

```
stem = Rectangle width 9 height 13
pale = Colorize stem palette Custom color 15126720
cap = Ellipse width 26 height 14
red = Colorize cap palette Custom color 13124658
mushroom = Combine pale red above pale distance -4
```

## Cut

Takes a shape away from another one. Use it for a moon, a keyhole or a broken edge.

The first dot is the object. The second one is what is cut out of it, and is not visible itself.

```
ball = Ellipse width 26 height 26
gold = Material ball material Gold surface Round
bite = Ellipse width 22 height 22
place = Move bite right 8 down -4
moon = Cut gold place
```

## Layer

Says that everything before it is one layer. Without it, every shape is a layer of its own.

It doesn't change the picture. But you can choose the layer in the list below the picture, and File > Export layers saves it as one file. Give it a good name, because the file gets it.

```
ball = Ellipse width 20 height 20
gold = Material ball material Gold surface Round
coin = Layer gold
```

## Move

Puts something somewhere else.

| Setting | What it does |
|---|---|
| Right | How many pixels to the right. A negative number goes to the left |
| Down | How many pixels down. A negative number goes up |

If something should always be next to something else, attach it in Combine instead. Then it follows.

```
ball = Ellipse width 12 height 12
gold = Material ball material Gold surface Round
place = Move gold right 8 down -7
```

## Center

Puts something exactly into the middle of the picture, whatever size it has. Useful at the end, just before Outline.

| Setting | What it does |
|---|---|
| Direction | Both ways, or only Left and right, or only Up and down |

```
ball = Ellipse width 12 height 12
gold = Material ball material Gold surface Round
away = Move gold right 8 down -7
middle = Center away
```

## Rotate

Turns something, like the hand of a clock.

| Setting | What it does |
|---|---|
| Degrees | How far. 90 is a quarter to the right, and a negative number goes to the left |
| Point right, Point down | The point that stays where it is. For an arm, that is the shoulder. The picture shows it as a cross |

If an Axis is connected, its point is used instead.

```
blade = Rectangle width 7 height 26
steel = Material blade material Steel surface Ridge
turned = Rotate steel degrees 45
```

## Bend

Bends something at a joint. Use it for knees, elbows and tails.

One side of the joint stays, and the other one turns. In between, it stays closed and round.

| Setting | What it does |
|---|---|
| Degrees | How far it bends |
| Side | Which side moves: Below moves is right for a knee |
| Point right, Point down | Where the joint is. The picture shows it as a cross |

If an Axis is connected, its point is used instead. For an animation, give Degrees another value in some frames.

```
long = Rectangle width 8 height 26
leg = Colorize long palette Custom color 5011644
knee = Bend leg degrees 55 side Below_moves
```

## Rotate 3D

Turns something as if it were real, around an upright line. Use it for a coin that spins or a door that opens.

| Setting | What it does |
|---|---|
| Degrees | How far it is turned. At 90, you only see its side |
| Depth | How thick it is, in pixels. That is how wide its side is |

With an Axis, it turns around that line instead. For a door, put the line at its edge.

```
ball = Ellipse width 24 height 24
gold = Material ball material Gold surface Bevel size 3
coin = Rotate_3D gold degrees 50 depth 5
```

## Scale

Makes something larger or smaller. The pixels stay as small as all others.

| Setting | What it does |
|---|---|
| Size | For both directions. 100% changes nothing, and 50% is half as large |
| Width, Height | Only for one direction |

For a single shape, it is easier to change its own Width and Height.

```
star = Polygon width 28 height 28 corners 5 star 0.5
gold = Material star material Gold surface Bevel size 2
small = Scale gold size 50
```

## Mirror

Turns something around, as in a mirror. If you need both sides, for example two wings, connect the original and the mirrored one to Combine.

| Setting | What it does |
|---|---|
| Direction | Left and right, or Up and down |

With an Axis, that line is the mirror.

```
wing = Curve kind Filled
points wing 0 6 3 -4 13 -12 corner 11 0 7 5 corner
red = Colorize wing palette Custom color 13124658
other = Mirror red
```

## Taper

Makes something narrower at one end. Use it for the tip of a blade, a carrot or a tree.

| Setting | What it does |
|---|---|
| Amount | How much narrower the end is. 100% makes a tip |
| Length | How much of the object gets narrower. 100% is all of it |
| Narrow end | At which end: Top, Bottom, Left or Right |

```
bar = Rectangle width 12 height 28
steel = Material bar material Steel surface Ridge
blade = Taper steel amount 100 length 40 narrow_end Top
```

## Repeat

Puts many copies into rows and columns. Use it for bricks, scales, windows and grass.

| Setting | What it does |
|---|---|
| Columns, Rows | How many copies |
| Right, Down | How far it is from one copy to the next |
| Shift | Moves every second row to the side, as for bricks |
| Scatter | Moves each copy by chance, up to this many pixels |
| Seed | Another number gives another chance, also for the Noise of each copy. All the same turns that off |

```
one = Rectangle width 9 height 5
clay = Material one material Cloth surface Bevel size 1
wall = Repeat clay columns 3 rows 4 right 10 down 6 shift 5
```

## Ring

Puts copies around a point. Use it for petals, the spokes of a wheel or the numbers of a clock.

| Setting | What it does |
|---|---|
| Copies | How many |
| Distance | How far they are from the middle |
| Degrees | Turns the whole ring |
| Turning | Copies turn makes each of them look outwards. Copies stay upright leaves them as they are |

With an Axis, its point is the middle.

```
petal = Ellipse width 8 height 12
pink = Colorize petal palette Custom color 14702766
flower = Ring pink copies 6 distance 8
```

## Axis

A line that other nodes use. It is never in the picture. Connect it to the orange dot of Rotate, Bend, Rotate 3D, Mirror or Ring.

With it, several nodes can turn around the same point, and you only have to move it once.

| Setting | What it does |
|---|---|
| Point right, Point down | Where the point is. Rotate, Bend and Ring only use this |
| Degrees | The direction of the line. At 0, it goes straight up |

```
bar = Rectangle width 6 height 20
steel = Material bar material Steel surface Ridge
end = Axis point_right 0 point_down 10
turned = Rotate steel end degrees 60
```

## Material

Gives something a material and a form. It decides how the light looks on it.

| Setting | What it does |
|---|---|
| Material | Steel, Gold, Leather, Wood, Stone, Glass, Cloth or Leaf. There are more ready ones, and those that you made in View > Palette. Custom takes your own colors. Keep material only changes the surface |
| Color, Dark 1 to Dark 8, Light 1 to Light 8 | Only for the material Custom: its color and its shades. Add them as in Colorize |
| Dark shades, Light shades | How many of them there are. The buttons change that |
| Edges, Width | Only for Custom: how two shades meet, as in Colorize |
| Shine | Only for the material Custom: how strongly it glints in the light of a game |
| Surface | Flat is a sheet. Ridge has an edge in the middle, like a blade. Round is like a ball. Bevel is flat with slanted edges. Custom is your own. Keep surface only changes the material |
| Size | How far the round or slanted part goes in from the edge, in pixels |
| Edge, Near edge, Near middle, Middle | Only for the surface Custom: how high the surface is, from its edge to its middle. Drag the points of the curve in the Inspector |

Another color for the same surface comes from a Colorize node after this one.

```
ball = Ellipse width 26 height 26
gold = Material ball material Gold surface Round size 12
```

## Edges

Keeps some edges flat, although the surface bends at the others. So a trunk stands on the ground, and two pieces next to each other look like one.

| Setting | What it does |
|---|---|
| Top, Right, Bottom, Left | Whether the surface bends at this edge or stays flat |

```
post = Rectangle width 20 height 24
wood = Material post material Wood surface Round size 8
standing = Edges wood bottom Bottom_flat
```

## Noise

Makes something uneven by chance, so that it looks natural.

| Setting | What it does |
|---|---|
| Changes | Shades makes spots that are lighter and darker. Bumps makes hollows and hills that catch the light. Color makes spots in another color. Edges frays the border |
| Amount | How much of it |
| Width, Height | How large the spots are. A small Width with a large Height gives the grain of wood or grass |
| Seed | Another number gives another pattern |
| Color | The color of the spots. Only for Color |

You can use several of them, one after the other.

```
ball = Ellipse width 28 height 26
green = Colorize ball palette Custom color 4030776
leaves = Noise green changes Bumps amount 80 width 4 height 3 seed 6
```

## Colorize

Gives something your own color, with the right shades for light and shadow.

| Setting | What it does |
|---|---|
| Palette | The shades from dark to bright. There are many ready ones, such as Leaf or Water, and those that you made in View > Palette. Custom takes your color. Plain takes it without any light and shadow. Classic and Fire give every material another color |
| Color | The color. Click on it to choose another one, or to pick it from the picture |
| Light 1 to Light 8 | The shades on the side of the light. Click on + Light shade to add one, and on x to remove one. Automatic means that Nodraw makes it from Color. Click on it to choose it yourself |
| Dark 1 to Dark 8 | The same for the side away from the light, with + Dark shade |
| Dark shades, Light shades | How many of them there are. The buttons change that |
| Shine | Only for the lamps in a game: how strongly it glints, like metal or water |
| Edges | Clear edges has a line between two shades. Checkered mixes them like a chessboard, which looks like a shade in between. It is best for things that don't move, because the pattern stays in its place |
| Width | Only for Checkered: how much of a shade is mixed |

If there are several of them one after the other, the last one counts.

```
ball = Ellipse width 26 height 26
round = Material ball material Steel surface Round size 12
green = Colorize round palette Custom color 5028864
```

## Gradient

Goes from one color to another one, in clear steps. Use it for skies, water, titles and glowing things.

Light and shadow come on top of it. For a sky, take them away with a Material before it: Keep material, and the surface Flat.

| Setting | What it does |
|---|---|
| Kind | Straight goes from one side to the other. Round goes from the middle to the outside |
| Start, Middle, End | The colors. If Middle is automatic, it is between the two others |
| Steps | How many different colors there are |
| Edges | Clear edges has straight lines between them. Checkered mixes the pixels, as in old games |
| Degrees | The direction. At 0, it goes from the top to the bottom. Only for Straight |

```
back = Rectangle width 30 height 30
flat = Material back material Keep_material surface Flat
sky = Gradient flat start 4007369 middle 14702766 end 16044059 steps 6
```

## Shade

Says how the light falls. Without this node, it comes from the top left.

| Setting | What it does |
|---|---|
| Light | Where the light comes from |
| Together | Lights all parts as one. For a tree, 60% makes one round crown out of many leaves |
| Shadows | How long the shadow is that one part throws on the next one, in pixels |
| Raised | Only for the lamps in a game: how many pixels further this sticks out |

It counts for everything before it. So a crown can have another light than its trunk.

```
ball = Ellipse width 16 height 16
green = Colorize ball palette Custom color 4030776
left = Move green right -7 down 4
right = Move green right 7 down 4
top = Move green down -5
leaves = Combine left right top
crown = Shade leaves together 70 shadows 3
```

## Outline

Puts a line of one pixel around something. It makes a picture clear on every background.

Put it at the end for a line around everything. If you put it before Combine, each part gets its own line.

| Setting | What it does |
|---|---|
| Color | The color of the line. A very dark blue or brown looks softer than black |

```
ball = Ellipse width 22 height 22
gold = Material ball material Gold surface Round
lines = Outline gold color 2761280
```

## Tileset

Makes all the pieces that a map in a game needs: the middle, the edges, and the corners, so that they fit together.

The first dot is the ground, as large as one tile. The next one is the top border, a strip that lies on the ground. Nodraw turns it for the three other sides, unless you connect other borders to the dots below it.

Export it with File > Export and Tileset for Godot. There, you draw your map with a brush, and Godot chooses the right piece.

| Setting | What it does |
|---|---|
| Corners | How round the corners are, in pixels |

```
ground = Rectangle width 16 height 16
grass = Material ground material Leaf surface Flat
blades = Noise grass amount 60 width 1 height 3 seed 4
strip = Rectangle width 16 height 4
earth = Material strip material Wood surface Round size 2
sides = Edges earth top Top_bends right Right_flat bottom Bottom_flat left Left_flat
border = Move sides down -6
all = Tileset blades border corners 5
o = Output all width 16 height 16
```

## Output

The end of the drawing. What is connected to it is your picture. There is only one, and you can't delete it.

| Setting | What it does |
|---|---|
| Width, Height | The size of the picture in pixels. Everything counts from its middle |
| Kind | Single picture is right for most things. The three kinds of Tile are for what you repeat next to each other: what goes out on one side comes in on the other. Panel is for the interface of a game, because Godot can stretch it. Font saves all letters of the Text node in it |
| Frames | How many pictures the animation has. For a Panel, these are its states |
| Speed | How many frames there are in a second |
| Ending | Whether the animation repeats, or stops at the end |
| Shades | Four levels from dark to bright are clear, like in old games. Eight levels are softer, and best for large things |

```
one = Rectangle width 15 height 7
clay = Material one material Cloth surface Bevel size 1
wall = Repeat clay columns 2 rows 4 right 16 down 8 shift 8
o = Output wall width 32 height 32 kind Tile
```

## Group

A node that you made out of others. Its settings are those that you chose inside, with Show outside. See also: Your own nodes.

The dots at its left are the inputs that are still free inside, or that come from outside.

```
guard = Group
  plank = Rectangle width 22 height 6
  gold = Material plank material Gold surface Bevel size 2
  show plank width height
end
```
