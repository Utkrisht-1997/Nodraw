# SPDX-License-Identifier: CC0-1.0
extends Node2D

const SPEED := 40.0
# Where a person can walk: the grass, without its edge.
const GROUND := Rect2(12, 98, 296, 78)

var night := false

@onready var person: Sprite2D = $People/Person
@onready var steps: AnimationPlayer = $People/Person/AnimationPlayer


func _ready() -> void:
	# A small picture, enlarged by a whole number. So all pixels have the same size.
	get_window().content_scale_size = Vector2i(320, 180)
	get_window().content_scale_stretch = Window.CONTENT_SCALE_STRETCH_INTEGER
	get_window().size = Vector2i(960, 540)
	$Interface/Button.pressed.connect(_change_time)
	var cells: Array[Vector2i] = []
	for column in 12:
		for row in 4:
			cells.append(Vector2i(column, row))
	# Godot chooses the tile with the right borders for each place.
	$Map.set_cells_terrain_connect(cells, 0, 0)


func _process(delta: float) -> void:
	var way := Input.get_vector("ui_left", "ui_right", "ui_up", "ui_down")
	if way != Vector2.ZERO:
		$Interface/Title.hide()
		steps.play("play")
		person.position = (person.position + way * SPEED * delta).clamp(GROUND.position, GROUND.end)
		person.flip_h = way.x < 0 if way.x != 0 else person.flip_h
	else:
		steps.stop()


func _change_time() -> void:
	night = not night
	$Interface/Button.text = "Day" if night else "Night"
	var change := create_tween().set_parallel()
	change.tween_property($Dark, "color", Color(0.16, 0.18, 0.34) if night else Color(0.45, 0.45, 0.5), 1.5)
	change.tween_property($Sun, "energy", 0.0 if night else 0.8, 1.5)
	change.tween_property($People/Person/Lamp, "energy", 1.4 if night else 0.0, 1.5)
