// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NODRAW_PART_H
#define NODRAW_PART_H

#include "image.h"
#include "noise.h"
#include "ramp.h"
#include "shade.h"

typedef enum {
    MATERIAL_STEEL,
    MATERIAL_GOLD,
    MATERIAL_LEATHER,
    MATERIAL_WOOD,
    MATERIAL_STONE,
    MATERIAL_GLASS,
    MATERIAL_CLOTH,
    MATERIAL_LEAF,
    MATERIAL_COUNT,
} Material;

#define PALETTE_SHADES 4
#define FINE_SHADES 8
#define GRADIENT_MAX_STEPS 16

// Colors that change from one place to another, in clear steps. Without any steps, there is no gradient.
typedef struct {
    int steps;
    Color colors[GRADIENT_MAX_STEPS];
    Point from, to; // Where the noise of the shape would be, so that it turns and grows with it.
    bool round;     // It goes from the first place in all directions.
    bool checkered; // Two steps next to each other mix, like the squares of a chessboard.
} Gradient;

// Each material has its own shades, from darkest to brightest.
typedef struct {
    Color colors[MATERIAL_COUNT][PALETTE_SHADES];
} Palette;

extern const Palette PALETTE_CLASSIC;
extern const Palette PALETTE_FIRE;

typedef struct {
    Shape shape;
    Surface surface;
    Material material;
    // Used instead of the material's colours, unless they are transparent.
    Color own[PALETTE_SHADES];
    Ramp ramp;   // If it is used, these take the place of those in own.
    int painted; // Which colors the painting of the shape has: 0 is none, 1 is exact, and 2 is with light.
    bool custom; // The colors were chosen by the user, so the material doesn't say how much it glints. Shine does.
    double shine; // From 0 to 1.
    bool hidden; // Takes up its space, but is not drawn.
    int group;   // Layers with the same number line up with the pixels together.
    bool exact;    // Its points were placed by hand, so it never lines up with the pixels.
    bool letter;   // Even single pixels of it stay.
    double turned; // By how many degrees. Mirroring changes the sign.
    bool attached; // Follows the parts of its group that are not attached.
    int light;     // A choice of the Shade node. 0 is from the top left.
    // Layers with the same number, if it isn't 0, went through the same Shade node. Together is how much they are lit
    // as one, from 0 to 1. Raised is how many pixels further they all stick out, only for the height map.
    int crown;
    double together, raised;
    Noise patches; // Where it is one shade darker or brighter.
    Noise spots; // Where it has these colors instead.
    Color spot_colors[PALETTE_SHADES];
    Gradient gradient; // Its colors take the place of those in own.
    int shadow; // How many pixels far it throws a shadow on what is behind it.
    const Palette *palette; // Used instead of the one in Colorize, unless it is NULL. Never freed.
    // If it isn't 0, this is not a shape, but a line around that many layers before it.
    int around;
    Color line;
    // If it isn't 0, there is no line. Instead, the last ones of those layers cut a hole into the others.
    int cutters;
    bool cutter; // One of those that cut, so it is never visible itself.
    Hole hole;     // Only used for a cutter, while its object is being shaded.
    int layer;     // The node that this part is a layer of: its shape, or the last Layer node.
} Part;

// Makes four shades of one colour, from darkest to brightest. The third is the colour itself.
void color_shades(Color color, Color shades[PALETTE_SHADES]);

// Puts (0, 0) within a pixel of center. Every straight part lines up with the pixels, so that it looks
// the same wherever it lands. Turned ones stay exactly where they are.
void parts_place(Part *parts, int count, Point center);

// Any number of parts, from back to front.
typedef struct {
    Part *layers;
    int count;
} Object;

// Makes an object with copies of these parts. Parts without corners are left out,
// and so are lines around nothing. Returns false if memory runs out. The caller must free it with object_free.
bool object_create(Object *object, const Part *parts, int count);
void object_free(Object *object);

// Step goes from 0 (darkest) to the number of shades of the picture - 1 (brightest).
typedef struct {
    bool filled;
    Material material;
    int step;
    int patch; // -1 or 1 where noise makes it darker or brighter. Step has that already.
    Color own[PALETTE_SHADES]; // The same as in Part.
    Ramp ramp;                 // If it is used, step is a number in its colors.
    bool custom;               // The same as in Part, and so is shine.
    double shine;
    bool line;                 // Part of an outline.
    bool shadowed;             // Already darker, because something is in the way of the light.
    bool letter;               // The same as in Part.
    int shadow;                // The same as in Part, and which way it falls: -1, 0 or 1.
    int shadow_x, shadow_y;
    Light facing;              // Which way the surface faces. All 0 for an outline.
    double height;             // How many pixels it sticks out. It lies on what it covers.
    int crown;                 // The same as in Part.
    double raised;
} ShadedPixel;

// The size of a picture in pixels.
typedef struct {
    int width, height;
    bool across, down; // What leaves on one side comes in at the other, so that the picture can be repeated.
    bool fine; // Has FINE_SHADES instead of PALETTE_SHADES. The others are in between.
} Canvas;

// The pixels between these, without right and bottom.
typedef struct {
    int left, right, top, bottom;
} Area;

// A picture that is shaded but has no colours yet. Pixels are stored in rows.
typedef struct {
    int width, height;
    bool across, down, fine; // The same as in Canvas.
    ShadedPixel *pixels;
    Area used; // Outside of this, all pixels are empty. So a small object in a large picture takes little time.
} ShadedImage;

// Starts empty. Returns false if the size is not allowed or memory runs out.
// The caller must free it with shaded_free.
bool shaded_create(ShadedImage *shaded, int width, int height);
// The same, with the size of another one, and repeated like that.
bool shaded_create_like(ShadedImage *shaded, const ShadedImage *other);
void shaded_free(ShadedImage *shaded);

// Has to be called for every pixel that gets filled, unless the functions below fill it.
void shaded_use(ShadedImage *shaded, int x, int y);

// Covers what was there before.
void part_shade(ShadedImage *shaded, const Part *part, Light light);

// Puts front on top of shaded. Front throws its shadows on it first. Both must have the same size.
void shaded_cover(ShadedImage *shaded, const ShadedImage *front);

// Clears filled pixels that touch the rest of the art at one corner or not at all.
// Returns false, without changing anything, if memory runs out.
bool shaded_clean(ShadedImage *shaded);

// Puts a line around everything, one pixel thin. Where an earlier line is at the outside, it
// gets the new color instead of a second line. Returns false in the same case.
bool shaded_outline(ShadedImage *shaded, Color color);

// What the pixels of an image say. All but the first are for a game that has its own light.
typedef enum {
    DRAW_FINISHED,
    DRAW_COLORS,  // Without any light or shadow.
    DRAW_NORMALS, // Which way the surface faces: red is right, green is up and blue is towards the viewer.
    DRAW_HEIGHTS, // How far it sticks out. White is as high as the image is wide.
    DRAW_GLINTS,  // The color of a glint. The less transparent it is, the smaller is the glint.
    DRAW_SHADES,  // As if the light had the same brightness everywhere: DRAW_SHADES + 1 is one step brighter.
    DRAWING_COUNT,
    // For objects with their own number of shades: DRAW_STEPS + 1 has the second darkest shade of every pixel.
    DRAW_STEPS = DRAW_SHADES + FINE_SHADES,
    // How many there are. The alpha is 255 - 9 * dark shades - light shades, and 174 for eight even ones. If they are
    // checkered, it is 82 less.
    DRAW_STEP_COUNTS = DRAW_STEPS + 2 * RAMP_MOST + 1,
    DRAW_STEP_WIDTHS, // How wide the chessboard is. The alpha is 255 - percent.
} Drawing;

// Pixels of the image where nothing is shaded are left alone.
void shaded_color(const ShadedImage *shaded, const Palette *palette, Image *image);

// The same, but for any drawing.
void shaded_draw(const ShadedImage *shaded, const Palette *palette, Drawing drawing, Image *image);

#endif
