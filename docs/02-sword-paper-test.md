# Paper test: one sword

Status: accepted as a starting point. The owner can only judge it in use, so the
real test moves to session 13 (how it looks) and M2 (how it feels to use).

The question: could someone who can't draw understand this graph and change it
to get the sword they want?

Target: a 32x32 item icon. Steel blade, gold guard, leather handle, gold pommel
(the knob at the end), pointing to the top right.

## 1. What the beginner sees

```
Blade  ----+
Guard  ----+
Handle ----+--> Assemble sword --> Rotate --> Pixel finish --> Export
Pommel ----+                                       ^
                                                   |
                                        Palette ---+
```

Nine nodes. This opens as a starter graph, already connected and showing a
finished sword. The beginner changes it instead of building it.

### Settings

Sizes are in pixels of the final image.

| Node | Settings and starting values |
|---|---|
| Blade | Length 26, width 5, tip length 6, taper 10%, material Steel |
| Guard | Width 11, thickness 2, curve 0, material Gold |
| Handle | Length 8, width 3, material Leather |
| Pommel | Shape Round, size 4, material Gold |
| Assemble sword | None; parts snap together |
| Rotate | 45 degrees |
| Pixel finish | Canvas 32x32, light from top left, 4 shades, outline Dark |
| Palette | Steel, gold and leather, 4 colours each |
| Export | File name, scale 1x |

Size check: the sword is 40 pixels long, but at 45 degrees it takes up about
31 pixels each way including its outline. It fits, with almost no room to spare.
The program therefore needs a "fit to canvas" option or a clear warning.

## 2. Inside the nodes

### Blade

```
Rectangle --+
            +--> Join --> Taper --> Surface: Ridge --> Material --> Attach points
Triangle  --+
```

"Surface: Ridge" says the blade is highest along its centre line. That is what
lets the program make one side light and the other dark.

Guard, handle and pommel follow the same pattern: make a shape, give it a
surface, give it a material, mark where it attaches. The handle and pommel use a
Round surface; the guard uses Bevel.

### Pixel finish

```
To pixels --> Shade from light --> Clean up --> Apply palette --> Outline
```

| Step | What it does |
|---|---|
| To pixels | Decides which pixels each part covers, with no blurry edges |
| Shade from light | Gives each pixel a brightness step from its surface and the light |
| Clean up | Removes lone pixels and uneven steps along edges |
| Apply palette | Turns material plus brightness step into a colour |
| Outline | Adds a one-pixel dark border |

Rotation happens before "to pixels", so edges are not damaged by turning finished
pixels. It also happens before shading, so the light stays at the top left
whatever the angle.

## 3. Trying it as a beginner

| Goal | Action | Difficulty |
|---|---|---|
| Dagger | Blade length 26 to 12 | Easy |
| Broadsword | Blade width 5 to 8, guard width 11 to 15 | Easy |
| Fire sword | Choose another palette | Easy |
| 20 matching swords | Open Variations and pick favourites | Easy |
| Curved sabre | Add a Bend node between Blade and Assemble | Medium |
| Gem in the guard | Add a Shape, set its material, attach it to the guard | Medium |
| Jagged fantasy blade | Open Blade and change its shape, or paint an outline | Hard |

## 4. What this test taught us

1. **A plain shape is not enough.** Shading needs to know what a part is made of
   and how its surface bulges. So the main connection type is a **part**: shape,
   material, surface form and attach points.
2. **Parts must snap together.** Making beginners type positions would fail. Each
   part marks where others attach, for example "blade base" to "guard top".
3. **Painting needs two separate uses.** Rotating painted pixels looks bad, so:
   - *Paint a silhouette:* it becomes a part, then is shaded and rotated normally.
   - *Paint finished pixels:* it goes on top, after Pixel finish.
4. **Two extra nodes are needed:** Bend, and Assemble.
5. **Random values need sensible limits.** Each object node should state a good
   range for each setting, or Variations will produce broken swords.

## 5. Verdict so far

- **Understandable:** probably. The top level matches how people describe a sword.
- **Flexible:** easy changes are easy. Unusual shapes are still hard, and painting
  a silhouette is the best way out.
- **Good looking:** unknown. Paper can't answer this. The weakest points are likely
  to be the diagonal edges and the shading on a blade only 5 pixels wide. M1 exists
  to find out.

## 6. How to finish this test

Show section 1 to two or three game developers who can't draw, and ask:

1. What do you think each node does?
2. How would you turn this into a dagger?
3. What would you want to change that you can't see how to?

If most can answer the first two without help, M0 passes.
