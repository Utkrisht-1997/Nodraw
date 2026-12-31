// SPDX-License-Identifier: CC0-1.0
// Free to use in any game, also a closed one. Draws the shadow of a picture on the ground. See nodraw_picture.gd.
shader_type canvas_item;
render_mode unshaded;

uniform vec2 size = vec2(32.0); // One frame, in pixels.
uniform vec2 frame = vec2(0.0); // Its column and row.
uniform float foot = 32.0; // How far down the picture touches the ground.
uniform vec2 fall = vec2(0.5); // Where the shadow of something ends that is 1 pixel high.
uniform bool flip = false;
uniform float strength = 0.4;

varying vec2 place;

void vertex() {
	// Large enough for the shadow, whichever way it falls.
	vec2 side = sign(VERTEX);
	place = vec2(size.x * 0.5, foot) + side * vec2(size.x * 0.5 + size.y * abs(fall.x), size.y * (abs(fall.y) + 1.0));
	VERTEX = place - size * 0.5;
}

// Whether the picture has something this high that throws its shadow here.
bool is_covered(sampler2D picture, vec2 pixel, float height, vec2 pixel_size) {
	vec2 from = vec2(pixel.x - height * fall.x, foot - height);
	from.x = flip ? size.x - from.x : from.x;
	if (height <= 0.0 || from.x < 0.0 || from.x >= size.x || from.y < 0.0) {
		return false;
	}
	return texture(picture, (frame * size + floor(from) + 0.5) * pixel_size).a > 0.5;
}

void fragment() {
	// Whole pixels, like the picture. In a flat shadow, several heights fall on the same one.
	vec2 pixel = floor(place) + 0.5;
	bool covered = false;
	for (int i = 0; i < 9; i++) {
		float height = (pixel.y - foot + float(i - 4) / 8.0) / fall.y;
		covered = covered || is_covered(TEXTURE, pixel, height, TEXTURE_PIXEL_SIZE);
	}
	COLOR = vec4(0.0, 0.0, 0.0, covered ? strength : 0.0);
}
