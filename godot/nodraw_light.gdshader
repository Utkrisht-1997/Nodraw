// SPDX-License-Identifier: CC0-1.0
// Free to use in any game, also a closed one. For Godot 4 and the pictures of "Save for game light...".
shader_type canvas_item;

uniform sampler2D height_map : hint_default_black, filter_nearest, repeat_disable;
// Every shade of the picture, the darkest at the top. With own_shades, the light only chooses one of them, so the
// picture has the same colors as in Nodraw. Without it, the light makes one color darker.
uniform sampler2D shade_map : source_color, filter_nearest, repeat_disable;
uniform bool own_shades = false;
// Whether metal and glass glint, which they don't in Nodraw.
uniform bool glints = true;
// How many frames of an animation or tiles are next to each other, and how many rows there are.
uniform ivec2 frames = ivec2(1, 1);
uniform bool shadows = true;
// How many clear steps the light has, as in pixel art. 0 makes it smooth. With own_shades, the shade map decides.
uniform int shades : hint_range(0, 8) = 4;

varying vec2 corner;
varying flat vec4 tint;
varying flat mat2 to_sprite;
varying vec2 flip;

void vertex() {
	corner = VERTEX;
	tint = COLOR;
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

// A shadow makes the picture one shade of its material darker, as in Nodraw. With 8 shades, that is two steps.
// How far this pixel is into its shade, so 2.5 is the middle of shade 2. The color itself is in the middle, as in Nodraw.
float find_place(float brightness, int darks, int lights) {
	return brightness < 0.5 ? brightness * 2.0 * float(darks)
		: brightness < 0.75 ? float(darks) + (brightness - 0.5) * 4.0
		: float(darks) + 1.0 + (brightness - 0.75) * 4.0 * float(lights);
}

// Where two shades meet, every second pixel has the next one. The pattern begins again in every frame.
int mix_shades(vec2 uv, float place, float width) {
	ivec2 size = textureSize(height_map, 0);
	ivec2 pixel = ivec2(floor(uv * vec2(size))) % (size / frames);
	float edge = floor(place + 0.5);
	return int(abs(place - edge) < width / 2.0 ? edge - float((pixel.x + pixel.y) % 2) : floor(place));
}

vec3 find_shade(vec2 uv, float brightness, bool in_shadow, bool is_flat) {
	int count = textureSize(shade_map, 0).y / textureSize(height_map, 0).y;
	int shade_count = count;
	int step = -1;
	int darker = count / 4;
	// With more than 8 rows, every pixel has its own number of shades, and the last row says how many.
	if (count > 8) {
		float alpha = texture(shade_map, vec2(uv.x, (float(count - 1) + uv.y) / float(count))).a;
		int counts = 255 - int(round(alpha * 255.0));
		// More than 81 means that they are checkered, and the row above says how wide.
		bool mixed = counts > 81;
		counts -= mixed ? 82 : 0;
		int darks = counts / 9;
		int lights = counts % 9;
		shade_count = 8;
		darker = 2;
		// 81 means eight even ones.
		if (counts != 81) {
			shade_count = darks + 1 + lights;
			darker = max(int(round(float(darks + lights) / 3.0)), 1);
			float place = find_place(brightness, darks, lights);
			step = int(floor(place));
			// A flat side has the same brightness everywhere, so all of it would become a chessboard.
			if (mixed && !is_flat) {
				alpha = texture(shade_map, vec2(uv.x, (float(count - 2) + uv.y) / float(count))).a;
				step = max(mix_shades(uv, place, round((1.0 - alpha) * 255.0) / 100.0), 0);
			}
		}
	}
	step = step < 0 ? int(floor(brightness * float(shade_count))) : step;
	step = max(clamp(step, 0, shade_count - 1) - (in_shadow ? darker : 0), 0);
	return texture(shade_map, vec2(uv.x, (float(step) + uv.y) / float(count))).rgb;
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
	float brightness = max(0.0, dot(NORMAL, direction));
	bool in_shadow = shadows && is_in_shadow(UV, direction);
	vec3 lit = own_shades ? tint.rgb * find_shade(UV, brightness, in_shadow, length(NORMAL.xy) < 0.01) : COLOR.rgb * to_steps(brightness);
	// Without a specular map, this is 1, or almost. What glints has less than half of that.
	if (glints && SPECULAR_SHININESS.a < 0.9 && !in_shadow) {
		float glint = find_glint(NORMAL, direction, SPECULAR_SHININESS.a);
		// Rounded, because a weak glint would disappear otherwise.
		lit += SPECULAR_SHININESS.rgb * (shades > 1 ? round(min(1.0, glint) * float(shades - 1)) / float(shades - 1) : glint);
	}
	if (in_shadow && !own_shades) {
		lit = vec3(0.0);
	}
	LIGHT = vec4(lit * LIGHT_COLOR.rgb * LIGHT_ENERGY, LIGHT_COLOR.a);
}
