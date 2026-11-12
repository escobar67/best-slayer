extends GdUnitTestSuite
## Story hud-007 (GDD HUD de combat R8, Edge Case 16:10 / 21:9) : à 75 % et 125 %, tous les éléments du HUD
## restent dans l'écran et ancrés à leurs coins ; l'opacité s'applique au HUD mais pas aux bannières ;
## mise à jour en direct au signal `gameplay_changed`.

const Rng := preload("res://src/core/rng.gd")

var arena: Node
var hud: CanvasLayer
var _saved := {}


func before_test() -> void:
	_saved = Settings.gameplay.duplicate()
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	hud = arena.get_node("HUD") as CanvasLayer


func after_test() -> void:
	Settings.gameplay = _saved
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _apply_settings(scale: float, opacity: float) -> void:
	Settings.gameplay["hud_scale"] = scale
	Settings.gameplay["hud_opacity"] = opacity
	Settings.gameplay_changed.emit()   # même chemin que le curseur des options
	await get_tree().process_frame


func _offscreen() -> Array[String]:
	var view := Rect2(Vector2.ZERO, hud.get_viewport().get_visible_rect().size).grow(1.0)
	var out: Array[String] = []
	for n in hud.find_children("*", "Control", true, false):
		var c := n as Control
		if not c.is_visible_in_tree() or c.size == Vector2.ZERO or c.get_parent() is Container:
			continue
		var r := c.get_global_transform() * Rect2(Vector2.ZERO, c.size)
		if not view.encloses(r):
			out.append("%s %s" % [c.get_path(), str(r)])
	return out


func test_everything_stays_on_screen_at_125() -> void:
	await _apply_settings(1.25, 1.0)
	assert_array(_offscreen()).is_empty()
	var root: Control = hud.get("root")
	var r := root.get_global_transform() * Rect2(Vector2.ZERO, root.size)
	assert_vector(r.size).is_equal_approx(hud.get_viewport().get_visible_rect().size, Vector2(0.5, 0.5))


func test_everything_stays_on_screen_at_75() -> void:
	await _apply_settings(0.75, 1.0)
	assert_array(_offscreen()).is_empty()
	assert_vector((hud.get("kills_label") as Control).scale).is_equal(Vector2(0.75, 0.75))


func test_opacity_applies_to_hud_but_not_banner() -> void:
	await _apply_settings(1.0, 0.5)
	assert_float((hud.get("kills_label") as Control).modulate.a).is_equal_approx(0.5, 0.001)
	assert_float((hud.get("root") as Control).modulate.a).is_equal_approx(0.5, 0.001)
	assert_bool((hud.get("banner") as Control).has_meta("hud_fixed")).is_true()


func test_out_of_range_settings_are_clamped() -> void:
	await _apply_settings(3.0, 0.0)
	assert_vector((hud.get("kills_label") as Control).scale).is_equal(Vector2(1.25, 1.25))
	assert_float((hud.get("kills_label") as Control).modulate.a).is_equal_approx(0.5, 0.001)
