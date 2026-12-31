// SPDX-License-Identifier: CC0-1.0
// Free to use in any game, also a closed one. For Godot 4 and the pictures of "Save for game light...".
shader_type canvas_item;

uniform sampler2D height_map : hint_default_black, filter_nearest, repeat_disable;
uniform bool shadows = true;
// How many clear steps the light has, as in pixel art. 0 makes it smooth.
uniform int shades : hint_range(0, 8) = 4;

varying vec2 corner;
varying flat mat2 to_sprite;
varying vec2 flip;

void vertex() {
	corner = VERTEX;
	// Which way the light goes in the picture, even if the sprite or the camera is turned.
	to_sprite = inverse(mat2(CANVAS_MATRIX * MODEL_MATRIX));
}

void fragment() {
	// Flip H and Flip V only change the UV, so the matrix doesn't know about them.
	flip = sign(dFdx(UV) * dFdx(corner) + dFdy(UV) * dFdy(corner));
}

bool is_in_shadow(vec2 uv, vec3 light) {
	vec2 size = vec2(textureSize(height_map, 0));
	// White is as high as the picture is wide, so heights are in pixels too.
	float height = texture(height_map, uv).r * size.x;
	vec2 direction = flip * (to_sprite * light.xy);
	// An outline has no height, and it looks the same from every side.
	if (height == 0.0 || length(direction) == 0.0) {
		return false;
	}
	direction = normalize(direction);
	float rise = light.z / length(light.xy);
	vec2 start = floor(uv * size) + 0.5;
	// The picture has only 256 different heights, so small differences mean nothing.
	float gap = 0.25 + size.x / 255.0;
	for (int i = 1; i < 256; i++) {
		vec2 pixel = start + direction * float(i);
		float ray = height + gap + rise * float(i);
		if (ray > size.x || any(lessThan(pixel, vec2(0.0))) || any(greaterThan(pixel, size))) {
			return false;
		}
		vec4 other = texture(height_map, pixel / size);
		if (other.a > 0.0 && other.r * size.x > ray) {
			return true;
		}
	}
	return false;
}

void light() {
	vec3 direction = LIGHT_DIRECTION;
	if (!LIGHT_IS_DIRECTIONAL) {
		// A lamp shines on the middle of every pixel, so that each of them has only one color.
		vec2 pixel = UV * vec2(textureSize(height_map, 0));
		vec2 to_middle = inverse(to_sprite) * (flip * (floor(pixel) + 0.5 - pixel));
		direction = normalize(LIGHT_POSITION - LIGHT_VERTEX - vec3(to_middle, 0.0));
	}
	float brightness = max(0.0, dot(NORMAL, direction));
	if (shades > 1) {
		brightness = min(1.0, floor(brightness * float(shades)) / float(shades - 1));
	}
	if (shadows && is_in_shadow(UV, direction)) {
		brightness = 0.0;
	}
	LIGHT = vec4(COLOR.rgb * LIGHT_COLOR.rgb * LIGHT_ENERGY * brightness, LIGHT_COLOR.a);
}
