# The way to the design of the interface

## The goal

The owner wants to make **a whole game with nothing but Nodraw**: its items, characters and animations, its
backgrounds and even its interface. It should look good in moving light, such as that of Sea of Stars, but
**Nodraw must not be limited to one viewing angle**.

**Only pixel art.** Vector art, digital painting and everything else wait until the owner has made at least two games
with pixel art. Nothing is built or prepared for them before that.

## How we work from here

- The pull requests stay as small as before, with the same kind of description.
- Claude merges them when all four checks pass. The owner doesn't review or test them.
- When everything below is done, the owner and Claude **design the interface together**.
- After that the owner makes a game with it, and says what is missing.

## Order of work

| # | Piece | What you can do |
|---|---|---|
| 46 | **Noise** | Give a surface patches, bumps, spots of a color or rough edges, from a seed |
| 47 | Pictures of any size | A canvas that is wider than high, large enough for a background |
| 48 | Seamless tiles | A tile that fits to itself on every side, and a view that shows it repeated |
| 49 | Repeat | Bricks, planks, fences and scales: many copies in rows, or around a point |
| 50 | Tileset | A tileset for Godot 4 with all edges and corners, from a tile and its borders |
| 51 | Curve | Draw a line or a filled shape with points that you drag in the picture |
| 52 | Gradient | Skies, water and glow, in clear steps |
| 53 | Animation | Change any setting over time, play it, and save all pictures as one for Godot |
| 54 | Characters | Limbs that bend at a joint, and a first character that walks |
| 55 | Pictures for the interface | Panels and buttons that Godot can stretch, and text from pixels |
| 56 | Variations | One graph makes many different swords, from a seed |
| 57 | Palettes of your own | One set of colors for the whole game |
| 58 | Paint and import | Change single pixels by hand, and use a PNG as a node |
| 59 | Light in a game, second part | Shadows on the ground, and light pictures for tiles and animations |
| 60 | Boxes in other files, and looking inside a chain | Use your own nodes in every drawing |
| 61 | Examples | A small scene in Godot where everything comes from Nodraw |

Then comes the design of the interface. A piece can move if another one needs it first.

## Rules for new nodes

- A node works with **any object**, and keeps working after Move, Rotate, Scale and Mirror.
- Everything that changes a finished picture also has to be right in the **pictures for game light**.
- No node decides from where the world is seen.
