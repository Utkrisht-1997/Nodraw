# Nodraw pictures in the light of Godot 4

`nodraw_light.gdshader` lets a lamp in your game light a picture from Nodraw, with shadows inside of the picture and
the clear shades of pixel art.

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

The shader has no conditions ([CC0](https://creativecommons.org/publicdomain/zero/1.0/)), so you can use it in any
game. The rest of Nodraw is under the GPL.
