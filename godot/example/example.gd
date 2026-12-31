# SPDX-License-Identifier: CC0-1.0
extends Node2D

@onready var lamp: PointLight2D = $Lamp
@onready var pictures: Array[Node] = $Pictures.get_children()


func _ready() -> void:
	for picture: Sprite2D in pictures:
		# A picture of another size gets the same place.
		picture.scale = Vector2.ONE * 320 / picture.texture.get_width()


func _input(event: InputEvent) -> void:
	if event is InputEventMouseMotion:
		lamp.position = event.position


func _process(delta: float) -> void:
	for picture: Sprite2D in pictures:
		picture.rotation += Input.get_axis("ui_left", "ui_right") * delta
	lamp.height = clampf(lamp.height + 100 * Input.get_axis("ui_down", "ui_up") * delta, 10, 300)
	$Text/Label.text = "Mouse: move the lamp    Left and right: turn    Up and down: height of the lamp (%d)" % lamp.height
