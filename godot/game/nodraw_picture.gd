# SPDX-License-Identifier: CC0-1.0
# Free to use in any game, also a closed one. Lets a picture from Nodraw throw a shadow on the ground, away from the
# light that is the strongest here.
extends Sprite2D

@export var ground_shadow := true
## How much of the ground you see: 1 is from above, and a small number is from the side.
@export_range(0.1, 1.0) var ground_view := 0.6
@export_range(0.0, 1.0) var shadow_strength := 0.45
## How far down the picture touches the ground, in pixels.
@export var foot := 0

const LONGEST := 2.0

var _shadow: Sprite2D
var _lights: Array[Node] = []
var _wait := 0.0


func _ready() -> void:
	_shadow = Sprite2D.new()
	_shadow.show_behind_parent = true
	_shadow.texture = (texture as CanvasTexture).diffuse_texture
	_shadow.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	_shadow.material = ShaderMaterial.new()
	_shadow.material.shader = preload("nodraw_shadow.gdshader")
	add_child(_shadow)


func _process(delta: float) -> void:
	# Looking for lights takes long in a large game, and there is rarely a new one.
	_wait -= delta
	if _wait <= 0:
		_lights = get_tree().root.find_children("*", "Light2D", true, false)
		_wait = 1.0
	var fall := Vector2.ZERO
	var strongest := 0.0
	for light: Variant in _lights:
		if not is_instance_valid(light) or not light.is_visible_in_tree() or not light.enabled:
			continue
		var found := _find_fall(light)
		if found.z > strongest:
			strongest = found.z
			fall = Vector2(found.x, found.y)
	_shadow.visible = ground_shadow and strongest > 0
	# The offset moves only the picture, not what belongs to it.
	_shadow.position = offset
	if _shadow.visible:
		_show(fall, minf(strongest, 1))


# Where the shadow of 1 pixel of height falls, and how strong the light is here.
func _find_fall(light: Light2D) -> Vector3:
	if light is DirectionalLight2D:
		var away: Vector2 = light.global_transform.y.normalized() * (1 - light.height) / maxf(light.height, 0.01)
		return Vector3(away.x, away.y, light.energy)
	var size := Vector2(texture.get_size()) / Vector2(hframes, vframes)
	var away := to_global(offset + Vector2(0, foot - size.y / 2)) - light.global_position
	var reach: float = light.texture.get_width() * light.texture_scale * light.global_scale.x / 2 if light.texture else 0.0
	var strength: float = light.energy * maxf(0, 1 - away.length() / maxf(reach, 1))
	away /= maxf(light.height, 1)
	return Vector3(away.x, away.y, strength)


func _show(fall: Vector2, strength: float) -> void:
	fall = global_transform.basis_xform_inv(fall * global_scale.abs()) if global_rotation != 0 else fall
	fall = Vector2(fall.x, fall.y * ground_view).limit_length(LONGEST)
	# Exactly to the side, it would be only a line, because a picture has no depth.
	fall.y = maxf(absf(fall.y), 0.25) * (-1.0 if fall.y < 0 else 1.0)
	var size := Vector2(texture.get_size()) / Vector2(hframes, vframes)
	var settings: ShaderMaterial = _shadow.material
	settings.set_shader_parameter("size", size)
	settings.set_shader_parameter("frame", Vector2(frame_coords))
	settings.set_shader_parameter("foot", foot)
	settings.set_shader_parameter("fall", fall)
	settings.set_shader_parameter("flip", flip_h)
	settings.set_shader_parameter("strength", shadow_strength * strength)
	# Or Godot would hide the shadow as soon as the picture itself is outside of the screen.
	var room := size * (LONGEST + 1)
	RenderingServer.canvas_item_set_custom_rect(_shadow.get_canvas_item(), true, Rect2(-room, room * 2))
