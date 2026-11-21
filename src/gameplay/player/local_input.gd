extends Node
## Lecture des entrées du héros LOCAL (ADR-0010) : seul endroit du héros qui touche à `Input`.
## Gère la caméra (souris, stick droit : présentation locale) et produit un InputFrame par tick de simulation.
## Les appuis survenus entre deux ticks sont mémorisés pour ne jamais être perdus.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var hero: Node   # le héros (player.gd) : caméra et réglages
## Caméra au stick droit suspendue (présentation locale) : vrai pendant la bande de cartes d'une offre en coop, quand le
## stick droit sert à changer de carte (GDD Multijoueur PVE, « Touche proposée », AM-06). La caméra souris continue.
var look_suspended := false
var _pending := 0
## Clic d'attaque vu enfoncé par ce lecteur (un clic qui sert à reprendre la souris ne compte pas)
var _attack_down := false


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_PAUSABLE
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _unhandled_input(event: InputEvent) -> void:
	var motion := event as InputEventMouseMotion
	if motion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		var sens: float = hero.call("_setting_gameplay", "mouse_sensitivity", hero.get("mouse_sensitivity"))
		hero.call("_rotate_camera", -motion.relative.x * sens, -motion.relative.y * sens)
		return
	if event is InputEventMouseButton and event.is_pressed() and Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED  # le clic sert juste à reprendre la souris
		return
	for pair in [["attack", InputFrame.ATTACK], ["skill", InputFrame.SKILL], ["ultimate", InputFrame.ULTIMATE],
			["jump", InputFrame.JUMP], ["dash", InputFrame.DASH]]:
		if event.is_action_pressed(pair[0]):
			_pending |= int(pair[1])
			if pair[0] == "attack":
				_attack_down = true
	if event.is_action_released("attack"):
		_attack_down = false


## Caméra au stick droit (présentation locale, pas de simulation).
func gamepad_look(delta: float) -> void:
	if Input.mouse_mode != Input.MOUSE_MODE_CAPTURED or look_suspended:
		return
	var v := Input.get_vector("look_left", "look_right", "look_up", "look_down")
	if v.length_squared() < 0.0001:
		return
	var sens := float(hero.call("_setting_gameplay", "gamepad_sensitivity", 2.6))
	hero.call("_rotate_camera", -v.x * sens * delta, -v.y * sens * delta)


## Construit le paquet du tick et vide les appuis mémorisés.
func build_frame(tick: int, yaw: float) -> RefCounted:
	var buttons := _pending
	_pending = 0
	var move := Input.get_vector("move_left", "move_right", "move_forward", "move_back")
	_attack_down = _attack_down and Input.is_action_pressed("attack")
	var held := InputFrame.ATTACK if _attack_down else 0
	return InputFrame.make(tick, move, yaw, buttons, held)
