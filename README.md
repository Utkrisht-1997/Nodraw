# Nodraw

A free drawing tool for game developers who can't draw. You put simple shapes together with **nodes**, and Nodraw makes
pixel art of them, with light, shadows and outlines. No AI is involved.

![A small game by day and by night, made only with Nodraw](docs/pictures/small-game.png)

Everything in this picture comes from the drawings in [examples](examples). The game itself is in
[godot/game](godot/game).

## What you can make

| What | How |
|---|---|
| Items, trees, characters | Shapes, materials, noise, curves, and single pixels that you paint yourself |
| Animations | Every setting can change over time. Limbs bend at a joint |
| Many different ones | One drawing makes hundreds of swords |
| Backgrounds and tilesets | Large pictures, seamless tiles, and tilesets with all borders |
| The interface of a game | Panels, buttons, titles, and a font of your own |
| Pictures for light | Godot 4 lights them, with shadows that move. See the [guide](godot/README.md) |

![The window of Nodraw, with the nodes, the picture, the settings and the animation](docs/pictures/window.png)

Everything for pixel art is there, and the [interface](docs/08-interface-plan.md) is finished in its first version. The
next step is to make a real game with it, and to change what is in the way. Press F1 in Nodraw for the help, or read it
[here](docs/help.md).

## Without the window

Nodraw can also make a picture from a drawing in the command line:

```
nodraw examples/sword.txt sword.png
```

## Licence

Nodraw is under the [GPL](LICENSE), version 3 or later. **What you draw with it is yours**, also for games that you sell.
The files for Godot are [CC0](https://creativecommons.org/publicdomain/zero/1.0/).
