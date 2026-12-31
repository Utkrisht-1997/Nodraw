# Nodraw pictures in the light of Godot 4

`nodraw_light.gdshader` lets a lamp in your game light a picture from Nodraw, with shadows inside of the picture and
the clear shades of pixel art.

## Try the example

Open `project.godot` in this folder with Godot 4, and press F5. Move the lamp with the mouse, and turn the pictures with
the arrow keys.

To see your own picture there, click **File > Export...** in Nodraw and choose the folder `example`. As long as
your drawing isn't saved as a file, the names start with `picture`, and it takes the place of the sword. Otherwise the
names start with that of your file, so rename them.

## Try the small game

Open `game/game.tscn`, and press F6. Walk with the arrow keys, and click on the button: at night, the person has a lamp.
Everything you see was drawn with Nodraw, and saved into this folder by it:

| What | Drawing in `examples` | What was ticked in **File > Export...** |
|---|---|---|
| Sky and hills | `hills.txt` | Only **Shaded picture**, because a sky must not have shadows |
| Meadow | `island.txt` | **Tileset for Godot** |
| Trees and flowers | `oak.txt`, `daisy.txt` | **Scene for Godot** |
| Person and flag | `walk.txt`, `flag.txt` | **Scene for Godot** |
| Title | `title.txt` | Only **Shaded picture** |
| Button and its letters | `button.txt`, `font.txt` | **Style for Godot**, **Font for Godot** |

Only `game.tscn` and `game.gd` were made in Godot. Four things in there are good to know for your own game:

- **Y Sort** is on for **People**, so whoever is further down is in front. For that, the **Offset** of each picture is
  set so that its feet are at its position.
- By day, **Dark** is black and the sun has an **Energy** of 1, so everything has the colors of Nodraw.
- The hills have another **Light Mask**, which only the sun has too. So the lamp doesn't light the sky.
- The game is only 320 x 180 pixels large, and is then enlarged by a whole number.

## Use it in your own game

1. In Nodraw, choose **File > Export...**, and then a folder of your Godot project.
2. In Godot, drag the scene from there into your own one. Its name ends with `_scene.tscn`, or with `_animation.tscn` if
   your drawing has several frames.
3. Add a **DirectionalLight2D** or a **PointLight2D**, and give it some **Height**. Without height, the light comes
   exactly from the side.
4. Add a **CanvasModulate** with a dark color, or the scene is already bright without the light.

Nodraw also puts `nodraw_light.gdshader`, `nodraw_shadow.gdshader` and `nodraw_picture.gd` into that folder. All pictures
in the folder use them. If you change them, they stay like that, because Nodraw never replaces them.

To change these settings, select the picture in its scene, and open **Material > Shader Parameters**. **Frames** has to
stay as it is.

| Setting | What it does |
|---|---|
| **Own Shades** | The light chooses one of the shades that the picture has in Nodraw. Without it, the light makes one color darker |
| **Glints** | Lets steel, gold and glass glint, which they don't in Nodraw |
| **Shadows** | What sticks out throws a shadow on what is behind it |
| **Shades** | How many clear steps the light has. 0 makes it smooth. Only without **Own Shades** |

### The same colors as in Nodraw

The colors are exactly the same if there is one white light with an **Energy** of 1, and the **CanvasModulate** is black:

| Setting of the DirectionalLight2D | The light of Nodraw from the top left |
|---|---|
| **Rotation** | -45 |
| **Height** | 0.41 |

With other values, the light comes from another side, and the colors stay. What makes everything brighter is a second
light or a brighter CanvasModulate, because Godot adds them up. For a night, make the CanvasModulate dark blue and turn the
sun off.

A few pixels can differ, because Godot finds more shadows inside of a picture than Nodraw draws. Without **Shadows**,
almost none do.

Was your picture saved by an older Nodraw? Then export it again. A map for a tileset stays as it is, so delete the file
that ends with `_map.tscn` first, but only if you haven't painted in that file itself.

### Glints

The specular map lets steel, gold and glass glint. Without this shader, Godot only uses it if **Specular > Shininess**
is less than 1, such as 0.99.

## Shadows on the ground

Every picture throws a shadow on the ground, away from the light that is the strongest there. The lower the light is, the
longer is the shadow. Select the picture in your scene to change it:

| Setting | What it does |
|---|---|
| **Ground Shadow** | Turns it off, for example for a sword in an inventory |
| **Ground View** | How much of the ground you see. 1 is for a game seen from above, a small number for one from the side |
| **Shadow Strength** | How dark it is |
| **Foot** | How far down the picture touches the ground. Nodraw has found that already |

The shadow is behind its own picture, but in front of everything that comes before it in the scene. So put the ground
first. Also turn on **Y Sort** for the node with your characters, or their order is wrong.

## Play an animation

If your drawing has several **Frames**, **Export...** saves them next to each other in each picture.
The scene then ends with `_animation.tscn`.

1. Drag that scene into your own one. It plays on its own. To change the speed in a script, set `speed_scale` of its
   **AnimationPlayer**.
2. Set its **Position** and **Scale** as you like.

Don't change the scene itself, because saving again from Nodraw replaces it. For collisions, put it into a scene of your
own, such as a **CharacterBody2D**.

## Panels and buttons of any size

Choose **Panel** as the kind of the Output. **File > Export...** then also saves a file that ends with `.tres`.

| Frames | What it is in Godot | How to use it |
|---|---|---|
| 1 | A **StyleBoxTexture** | Select a **PanelContainer**, and drag the file to **Theme Overrides > Styles > Panel** |
| 2 to 4 | A **Theme** with all states of a button | Select a **Button**, and drag the file to **Theme** |

If it looks blurred, set **Texture > Filter** of the node to **Nearest**. For the whole project, there is
**Rendering > Textures > Default Texture Filter** in the project settings.

## Write with your own font

Choose **Font** as the kind of the Output. The drawing needs a **Text** node, and the picture shows how that one looks.
**File > Export...** then saves all letters in this look, and a file that ends with `.fnt`. Godot knows it as a font.

1. Copy both files into your project.
2. Select a **Label**, and drag the `.fnt` file to **Theme Overrides > Fonts > Font**.
3. Set **Theme Overrides > Font Sizes > Font Size** to the number that Nodraw shows after saving, such as 22. Two or
   three times that is fine too. With any other size, some pixels would be wider than others.
4. If it looks blurred, set **Texture > Filter** to **Nearest**.

## Paint with a tileset

If your drawing ends with a **Tileset** node, **Export...** also saves a file that ends with
`_tileset.tres`, and a map that ends with `_map.tscn`.

1. Drag the map into your scene, and select it. It is a **TileMapLayer** with the right settings, and with the light.
2. Open **TileMap** at the bottom, and there the tab **Terrains**. Choose the terrain with the name of your drawing.
3. Paint. Godot chooses the tile with the right borders on its own.

You can add collisions to the tileset in Godot. Saving again from Nodraw only replaces the pictures, so they stay, and so
does the map. If you change the size of the tiles, delete the `.tres` file first.

A border throws its shadow only inside of its own tile. If the light is very low, the shadow ends there.

The shaders, the script and the example have no conditions ([CC0](https://creativecommons.org/publicdomain/zero/1.0/)), so you can
use them in any game. The rest of Nodraw is under the GPL.
