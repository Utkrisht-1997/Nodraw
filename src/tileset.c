// SPDX-License-Identifier: GPL-3.0-or-later
#include "tileset.h"

#include "nodes.h"
#include "sheet.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>

enum { TOP, RIGHT, BOTTOM, LEFT, SIDES };

static bool has(int mask, int neighbor)
{
    return (mask >> neighbor & 1) != 0;
}

int tileset_masks(int masks[TILESET_COLUMNS * TILESET_ROWS])
{
    int count = 0;
    for (int mask = 0; mask < 1 << NEIGHBOR_COUNT; mask++) {
        bool possible = true;
        for (int corner = NEIGHBOR_TOP_RIGHT; corner < NEIGHBOR_COUNT; corner += 2) {
            const bool sides = has(mask, corner - 1) && has(mask, (corner + 1) % NEIGHBOR_COUNT);
            possible = possible && (sides || !has(mask, corner));
        }
        if (possible) {
            masks[count++] = mask;
        }
    }
    return count;
}

// The pictures that all tiles are made of. A border has no pixels if there is none at all.
typedef struct {
    Image fill, borders[SIDES];
    int width, height;
} Pieces;

// Turns the border of another side to this one, so that the light still falls on it from the same direction.
static bool draw_border(const Object *border, int from, int side, Canvas canvas, Drawing drawing, Image *image)
{
    static const Point outside[SIDES] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    Object turned;
    bool made = object_create(&turned, border->layers, border->count);
    const double degrees = 90.0 * (side - from);
    // If the tile isn't square, the other side is nearer or further away.
    const double before = from % 2 == 0 ? canvas.height : canvas.width;
    const double away = ((side % 2 == 0 ? canvas.height : canvas.width) - before) / 2;
    for (int i = 0; made && i < turned.count; i++) {
        Part *layer = &turned.layers[i];
        layer->shape = shape_move(layer->shape, outside[from].x * away, outside[from].y * away);
        layer->shape = shape_rotate(layer->shape, (Point){0, 0}, degrees);
        layer->turned += degrees;
    }
    canvas.across = side % 2 == 0;
    canvas.down = !canvas.across;
    made = made && object_draw(&turned, canvas, drawing, image);
    object_free(&turned);
    return made;
}

// Along goes along the side, and depth goes away from it.
static Color get_border(const Pieces *pieces, int side, int along, int depth)
{
    const Image *image = &pieces->borders[side];
    return side == TOP    ? image_get(image, along, depth)
        : side == RIGHT   ? image_get(image, pieces->width - 1 - depth, along)
        : side == BOTTOM  ? image_get(image, along, pieces->height - 1 - depth)
                          : image_get(image, depth, along);
}

static Color find_color(const Pieces *pieces, int side, int along, int depth, Color fill)
{
    if (depth < 0) {
        return (Color){0};
    }
    const Color color = get_border(pieces, side, along, depth);
    if (color.a > 0) {
        return color;
    }
    // Further inside, there is the border. So this is already outside of it.
    for (int i = depth + 1; i < (side % 2 == 0 ? pieces->height : pieces->width) / 2; i++) {
        if (get_border(pieces, side, along, i).a > 0) {
            return (Color){0};
        }
    }
    return fill;
}

// Each quarter of a tile only depends on its two sides and the corner between them.
static Color find_pixel(const Pieces *pieces, int mask, int corner, int x, int y)
{
    const bool left = x < pieces->width / 2, top = y < pieces->height / 2;
    const int flat = top ? TOP : BOTTOM, upright = left ? LEFT : RIGHT;
    // From the corner of the tile.
    const int across = left ? x : pieces->width - 1 - x, down = top ? y : pieces->height - 1 - y;
    const bool flat_there = has(mask, 2 * flat), upright_there = has(mask, 2 * upright);
    const Color fill = image_get(&pieces->fill, x, y);
    if (!flat_there && !upright_there) {
        const bool round = across < corner && down < corner;
        const int nearest = down <= across ? down : across;
        const int depth = round ? (int)floor(corner - hypot(corner - across - 0.5, corner - down - 0.5)) : nearest;
        return down <= across ? find_color(pieces, flat, x, depth, fill) : find_color(pieces, upright, y, depth, fill);
    }
    if (!flat_there) {
        return find_color(pieces, flat, x, down, fill);
    }
    if (!upright_there) {
        return find_color(pieces, upright, y, across, fill);
    }
    const int diagonal = top ? (left ? NEIGHBOR_TOP_LEFT : NEIGHBOR_TOP_RIGHT)
                             : (left ? NEIGHBOR_BOTTOM_LEFT : NEIGHBOR_BOTTOM_RIGHT);
    if (has(mask, diagonal)) {
        return fill;
    }
    // Only the corner of the other ground is there, and the border goes around it.
    const int depth = corner > 0 ? (int)floor(hypot(across + 0.5, down + 0.5)) : down >= across ? down : across;
    return down >= across ? find_color(pieces, flat, x, depth, fill) : find_color(pieces, upright, y, depth, fill);
}

static bool draw_pieces(const Object *fill, const Object *const borders[4], Canvas canvas, Drawing drawing,
    Pieces *pieces)
{
    canvas.across = true;
    canvas.down = true;
    bool made = object_draw(fill, canvas, drawing, &pieces->fill);
    int first = TOP;
    while (first < LEFT && borders[first] == NULL) {
        first++;
    }
    for (int side = TOP; made && side < SIDES && borders[first] != NULL; side++) {
        const int from = borders[side] != NULL ? side : first;
        made = draw_border(borders[from], from, side, canvas, drawing, &pieces->borders[side]);
    }
    return made;
}

bool tileset_draw(const Object *fill, const Object *const borders[4], int corner, Canvas canvas, Drawing drawing,
    Image *image)
{
    int masks[TILESET_COLUMNS * TILESET_ROWS];
    const int count = tileset_masks(masks);
    Pieces pieces = {.width = canvas.width, .height = canvas.height};
    *image = (Image){0};
    const bool made = draw_pieces(fill, borders, canvas, drawing, &pieces)
        && image_create(image, canvas.width * TILESET_COLUMNS, canvas.height * TILESET_ROWS);
    for (int i = 0; made && i < count * canvas.width * canvas.height; i++) {
        const int tile = i / (canvas.width * canvas.height), pixel = i % (canvas.width * canvas.height);
        const int x = pixel % canvas.width, y = pixel / canvas.width;
        Color color = find_pixel(&pieces, masks[tile], corner, x, y);
        if (drawing == DRAW_HEIGHTS) {
            // White means as high as the picture is wide, and the whole picture is wider than a tile.
            color.r = color.g = color.b = (uint8_t)(color.r / TILESET_COLUMNS);
        }
        image_set(image, tile % TILESET_COLUMNS * canvas.width + x, tile / TILESET_COLUMNS * canvas.height + y, color);
    }
    image_free(&pieces.fill);
    for (int side = TOP; side < SIDES; side++) {
        image_free(&pieces.borders[side]);
    }
    return made;
}

// Adds to the text after length, as far as there is room. Returns the new length, even without room.
static int add(char *text, size_t size, int length, const char *format, ...)
{
    va_list values;
    va_start(values, format);
    const bool room = (size_t)length < size;
    length += vsnprintf(room ? text + length : NULL, room ? size - (size_t)length : 0, format, values);
    va_end(values);
    return length;
}

int tileset_write(const char *name, int width, int height, char *text, size_t size)
{
    static const char *const neighbors[NEIGHBOR_COUNT] = {"top_side", "top_right_corner", "right_side",
        "bottom_right_corner", "bottom_side", "bottom_left_corner", "left_side", "top_left_corner"};
    int masks[TILESET_COLUMNS * TILESET_ROWS];
    const int count = tileset_masks(masks);
    int length = add(text, size, 0, "[gd_resource type=\"TileSet\" format=3]\n\n");
    static const char *const pictures[] = {"color", "normal", "specular"};
    for (int i = 0; i < 3; i++) {
        length = add(text, size, length, "[ext_resource type=\"Texture2D\" path=\"%s_%s.png\" id=\"%s\"]\n", name,
            pictures[i], pictures[i]);
    }
    length = add(text, size, length, "\n[sub_resource type=\"CanvasTexture\" id=\"light\"]\n"
        "diffuse_texture = ExtResource(\"color\")\nnormal_texture = ExtResource(\"normal\")\n"
        "specular_texture = ExtResource(\"specular\")\n\n[sub_resource type=\"TileSetAtlasSource\" id=\"tiles\"]\n"
        "texture = SubResource(\"light\")\ntexture_region_size = Vector2i(%d, %d)\n", width, height);
    for (int i = 0; i < count; i++) {
        const int x = i % TILESET_COLUMNS, y = i / TILESET_COLUMNS;
        length = add(text, size, length, "%d:%d/0 = 0\n%d:%d/0/terrain_set = 0\n%d:%d/0/terrain = 0\n",
            x, y, x, y, x, y);
        for (int j = 0; j < NEIGHBOR_COUNT; j++) {
            if (has(masks[i], j)) {
                length = add(text, size, length, "%d:%d/0/terrains_peering_bit/%s = 0\n", x, y, neighbors[j]);
            }
        }
    }
    return add(text, size, length, "\n[resource]\ntile_size = Vector2i(%d, %d)\nterrain_set_0/mode = 0\n"
        "terrain_set_0/terrain_0/name = \"%s\"\nterrain_set_0/terrain_0/color = Color(0.4, 0.8, 0.3, 1)\n"
        "sources/0 = SubResource(\"tiles\")\n", width, height, name);
}

int tileset_write_map(const char *name, int shades, char *text, size_t size)
{
    return add(text, size, 0, "[gd_scene format=3]\n\n"
        "[ext_resource type=\"TileSet\" path=\"%s_tileset.tres\" id=\"tileset\"]\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_height.png\" id=\"height\"]\n"
        "[ext_resource type=\"Texture2D\" path=\"%s_shades.png\" id=\"shades\"]\n"
        "[ext_resource type=\"Shader\" path=\"" SHEET_SHADER "\" id=\"shader\"]\n\n"
        "[sub_resource type=\"ShaderMaterial\" id=\"material\"]\nshader = ExtResource(\"shader\")\n"
        "shader_parameter/height_map = ExtResource(\"height\")\n"
        "shader_parameter/shade_map = ExtResource(\"shades\")\n"
        "shader_parameter/own_shades = true\nshader_parameter/glints = false\n"
        "shader_parameter/frames = Vector2i(%d, %d)\n"
        "shader_parameter/shadows = true\nshader_parameter/shades = %d\n\n"
        "[node name=\"Map\" type=\"TileMapLayer\"]\ntexture_filter = 1\nmaterial = SubResource(\"material\")\n"
        "tile_set = ExtResource(\"tileset\")\n", name, name, name, TILESET_COLUMNS,
        TILESET_ROWS, shades);
}
