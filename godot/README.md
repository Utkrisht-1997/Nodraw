# Nodraw pictures in the light of Godot 4

`nodraw_light.gdshader` lets a lamp in your game light a picture from Nodraw, with shadows inside of the picture and
the clear shades of pixel art.

## Try the example

Open `project.godot` in this folder with Godot 4, and press F5. Move the lamp with the mouse, and turn the pictures with
the arrow keys.

To see your own picture there, click **Save for game light...** in Nodraw and choose the folder `example`. As long as
your drawing isn't saved as a file, the names start with `picture`, and it takes the place of the sword. Otherwise the
names start with that of your file, so rename them.

## Use it in your own game

1. In Nodraw, click **Save for game light...** and choose the folder of your Godot project.
2. Copy `nodraw_light.gdshader` into the same project.
3. Add a **Sprite2D**. For **Texture**, choose **New CanvasTexture** and click on it. Drag the color picture to
   **Diffuse > Texture**, the normal picture to **Normal Map > Texture**, and the specular picture to
   **Specular > Texture**.
4. In the Sprite2D, set **Texture > Filter** to **Nearest**.
5. In the Sprite2D, for **Material > Material**, choose **New ShaderMaterial** and click on it. Drag
   `nodraw_light.gdshader` to **Shader**, and the height picture to **Shader Parameters > Height Map**.
6. Add a **DirectionalLight2D** or a **PointLight2D**, and give it some **Height**. Without height, the light comes
   exactly from the side.
7. Add a **CanvasModulate** with a dark color, or the scene is already bright without the light.

| Setting | What it does |
|---|---|
| **Shadows** | What sticks out throws a shadow on what is behind it |
| **Shades** | How many clear steps the light has. 0 makes it smooth |

The specular map lets steel, gold and glass glint. Without this shader, Godot only uses it if **Specular > Shininess**
is less than 1, such as 0.99.

## Play an animation

If your drawing has several **Frames**, **Save for game light...** saves them next to each other in each picture. It
also saves a scene that ends with `_animation.tscn`.

1. Drag that scene into your own one. It plays on its own. To change the speed in a script, set `speed_scale` of its
   **AnimationPlayer**.
2. Set its **Position** and **Scale** as you like.

Don't change the scene itself, because saving again from Nodraw replaces it. For collisions, put it into a scene of your
own, such as a **CharacterBody2D**.

## Panels and buttons of any size

Choose **Panel** as the kind of the Output. **Save picture...** then also saves a file that ends with `.tres`.

| Frames | What it is in Godot | How to use it |
|---|---|---|
| 1 | A **StyleBoxTexture** | Select a **PanelContainer**, and drag the file to **Theme Overrides > Styles > Panel** |
| 2 to 4 | A **Theme** with all states of a button | Select a **Button**, and drag the file to **Theme** |

If it looks blurred, set **Texture > Filter** of the node to **Nearest**. For the whole project, there is
**Rendering > Textures > Default Texture Filter** in the project settings.

## Write with your own font

Choose **Font** as the kind of the Output. The drawing needs a **Text** node, and the picture shows how that one looks.
**Save picture...** then saves all letters in this look, and a file that ends with `.fnt`. Godot knows it as a font.

1. Copy both files into your project.
2. Select a **Label**, and drag the `.fnt` file to **Theme Overrides > Fonts > Font**.
3. Set **Theme Overrides > Font Sizes > Font Size** to the number that Nodraw shows after saving, such as 22. Two or
   three times that is fine too. With any other size, some pixels would be wider than others.
4. If it looks blurred, set **Texture > Filter** to **Nearest**.

## Paint with a tileset

If your drawing ends with a **Tileset** node, **Save for game light...** also saves a file that ends with
`_tileset.tres`.

1. Add a **TileMapLayer**. Drag that file to its **Tile Set**, and set **Texture > Filter** to **Nearest**.
2. Open **TileMap** at the bottom, and there the tab **Terrains**. Choose the terrain with the name of your drawing.
3. Paint. Godot chooses the tile with the right borders on its own.

You can add collisions to the tileset in Godot. Saving again from Nodraw only replaces the pictures, so they stay.
If you change the size of the tiles, delete the `.tres` file first.

The shader and the example have no conditions ([CC0](https://creativecommons.org/publicdomain/zero/1.0/)), so you can
use them in any game. The rest of Nodraw is under the GPL.
