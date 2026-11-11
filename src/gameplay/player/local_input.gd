extends Node
## Lecture des entrées du héros LOCAL (ADR-0010) : seul endroit du gameplay qui lit `Input`.
## - mémorise les appuis (fronts) reçus entre deux ticks et les rend dans `build_frame(tick, yaw)` ;
## - gère la souris (capture, clic de recapture qui ne déclenche PAS d'attaque) et la caméra (souris, stick droit),
##   qui restent locales et ne passent pas par la simulation.
## Le héros parent doit exposer `rotate_camera(yaw_delta, pitch_delta)`.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

const BUTTONS: Array[StringName] = [&"jump", &"dash", &"attack", &"skill", &"ultimate"]

## Appuis reçus depuis le dernier paquet
var _latched := {}
## Désactivé : paquets neutres (menus, fin de partie, tests)
var enabled := true


func capture_mouse() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func is_mouse_captured() -> bool:
	return Input.mouse_mode == Input.MOUSE_MODE_CAPTURED


func _unhandled_input(event: InputEvent) -> void:
	var hero := get_parent()
	var motion := event as InputEventMouseMotion
	if motion:
		if is_mouse_captured() and hero and hero.has_method("rotate_camera"):
			var sens := float(_setting_gameplay("mouse_sensitivity", 0.0025))
			hero.call("rotate_camera", -motion.relative.x * sens, -motion.relative.y * sens)
		return
	if event is InputEventMouseButton and event.is_pressed() and not is_mouse_captured():
		capture_mouse()  # le clic sert juste à reprendre la souris (GDD Contrôleur, cas « Alt-tab »)
		get_viewport().set_input_as_handled()
		return
	for action in BUTTONS:
		if InputMap.has_action(action) and event.is_action_pressed(action):
			_latched[action] = true


## Stick droit (manette) : vecteur de visée, nul si la souris n'est pas capturée.
func look_vector() -> Vector2:
	if not is_mouse_captured():
		return Vector2.ZERO
	return Input.get_vector("look_left", "look_right", "look_up", "look_down")


## Construit le paquet du tick et vide les appuis mémorisés.
func build_frame(tick: int, camera_yaw: float) -> RefCounted:
	if not enabled:
		_latched.clear()
		return InputFrame.make(tick, Vector2.ZERO, camera_yaw)
	var move := Input.get_vector("move_left", "move_right", "move_forward", "move_back")
	var buttons := {}
	for action in BUTTONS:
		buttons[String(action)] = bool(_latched.get(action, false))
	_latched.clear()
	return InputFrame.make(tick, move, camera_yaw, buttons)


## Simule un appui (tests, tutoriel) : passe par le même chemin qu'une vraie touche.
func press(action: StringName) -> void:
	_latched[action] = true


func _setting_gameplay(key: String, fallback: Variant) -> Variant:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return fallback
	return settings.gameplay.get(key, fallback)
