// SPDX-License-Identifier: CC0-1.0
// Free to use in any game, also a closed one. For Godot 4 and the pictures of "Save for game light...".
shader_type canvas_item;

uniform sampler2D height_map : hint_default_black, filter_nearest, repeat_disable;
// How many frames of an animation or tiles are next to each other, and how many rows there are.
uniform ivec2 frames = ivec2(1, 1);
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
	// The next frame must not throw a shadow on this one.
	vec2 frame = size / vec2(frames);
	vec2 first = floor(start / frame) * frame;
	// The picture has only 256 different heights, so small differences mean nothing.
	float gap = 0.25 + size.x / 255.0;
	for (int i = 1; i < 256; i++) {
		vec2 pixel = start + direction * float(i);
		float ray = height + gap + rise * float(i);
		if (ray > size.x || any(lessThan(pixel, first)) || any(greaterThan(pixel, first + frame))) {
			return false;
		}
		vec4 other = texture(height_map, pixel / size);
		if (other.a > 0.0 && other.r * size.x > ray) {
			return true;
		}
	}
	return false;
}

float to_steps(float brightness) {
	return shades > 1 ? min(1.0, floor(brightness * float(shades)) / float(shades - 1)) : brightness;
}

// How bright the glint is. Focus makes it smaller. Godot's own glint is weaker on slanted sides.
float find_glint(vec3 normal, vec3 light, float focus) {
	float power = exp2(15.0 * focus + 1.0) * 0.25;
	float match = max(0.0, dot(normal, normalize(light + vec3(0.0, 0.0, 1.0))));
	return pow(match, power) * (power + 8.0) / (6.0 * PI);
}

void light() {
	vec3 direction = LIGHT_DIRECTION;
	if (!LIGHT_IS_DIRECTIONAL) {
		// A lamp shines on the middle of every pixel, so that each of them has only one color.
		vec2 pixel = UV * vec2(textureSize(height_map, 0));
		vec2 to_middle = inverse(to_sprite) * (flip * (floor(pixel) + 0.5 - pixel));
		direction = normalize(LIGHT_POSITION - LIGHT_VERTEX - vec3(to_middle, 0.0));
	}
	vec3 lit = COLOR.rgb * to_steps(max(0.0, dot(NORMAL, direction)));
	// Without a specular map, this is 1, or almost. What glints has less than half of that.
	if (SPECULAR_SHININESS.a < 0.9) {
		float glint = find_glint(NORMAL, direction, SPECULAR_SHININESS.a);
		// Rounded, because a weak glint would disappear otherwise.
		lit += SPECULAR_SHININESS.rgb * (shades > 1 ? round(min(1.0, glint) * float(shades - 1)) / float(shades - 1) : glint);
	}
	if (shadows && is_in_shadow(UV, direction)) {
		lit = vec3(0.0);
	}
	LIGHT = vec4(lit * LIGHT_COLOR.rgb * LIGHT_ENERGY, LIGHT_COLOR.a);
}
