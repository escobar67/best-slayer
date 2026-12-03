extends Node
## Lecture des entrées du héros LOCAL (ADR-0010) : seul endroit du héros qui touche à `Input`.
## Gère la caméra (souris, stick droit : présentation locale) et produit un InputFrame par tick de simulation.
## Les appuis survenus entre deux ticks sont mémorisés pour ne jamais être perdus.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var hero: Node   # le héros (player.gd) : caméra et réglages
## Caméra au stick droit suspendue (présentation locale) : vrai pendant la bande de cartes d'une offre en coop, quand le
## stick droit sert à changer de carte (GDD Multijoueur PVE, « Touche proposée », AM-06). La caméra souris continue.
var look_suspended := false
## Menus au premier plan ouverts sur ce poste qui retiennent les commandes (menu pause, Forgeron, Marchand : plan
## multijoueur E06, relecture G1). En coop le jeu continue derrière eux : tant que ce compteur est > 0, le héros reçoit
## une trame neutre (aucun déplacement, aucun bouton) et les appuis sont ignorés. En solo ces menus mettent la partie en
## pause : rien ne change. Passer par `hold` / `release`, jamais l'écrire directement.
var blocked := 0
var _pending := 0
## Clic d'attaque vu enfoncé par ce lecteur (un clic qui sert à reprendre la souris ne compte pas)
var _attack_down := false


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_PAUSABLE
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


## Un menu de `owner` retient les commandes du héros local `hero` (coop : le jeu continue derrière le menu). Renvoie le
## lecteur retenu, à rendre par `release` ; null si le héros n'a pas de lecteur local.
## Exemple : `_held = LocalInput.hold(Feedback.local_hero_near(self))` à l'ouverture, `LocalInput.release(_held)` à la fermeture.
static func hold(local_hero: Node) -> Node:
	var reader := local_hero.get_node_or_null("LocalInput") if is_instance_valid(local_hero) else null
	if reader != null:
		reader.set("blocked", int(reader.get("blocked")) + 1)
	return reader


## Rend les commandes retenues par `hold` (sans effet si le lecteur a été libéré entre-temps).
static func release(reader: Node) -> void:
	if is_instance_valid(reader):
		reader.set("blocked", maxi(int(reader.get("blocked")) - 1, 0))


func _unhandled_input(event: InputEvent) -> void:
	var motion := event as InputEventMouseMotion
	if motion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		var sens: float = hero.call("_setting_gameplay", "mouse_sensitivity", hero.get("mouse_sensitivity"))
		hero.call("_rotate_camera", -motion.relative.x * sens, -motion.relative.y * sens)
		return
	if blocked > 0:
		return   # un menu au premier plan retient les commandes (ni action, ni reprise de la souris)
	if event is InputEventMouseButton and event.is_pressed() and Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED  # le clic sert juste à reprendre la souris
		return
	for pair in [["attack", InputFrame.ATTACK], ["skill", InputFrame.SKILL], ["ultimate", InputFrame.ULTIMATE],
			["jump", InputFrame.JUMP], ["dash", InputFrame.DASH], ["interact", InputFrame.INTERACT]]:
		if event.is_action_pressed(pair[0]):
			_pending |= int(pair[1])
			if pair[0] == "attack":
				_attack_down = true
	if event.is_action_released("attack"):
		_attack_down = false


## Caméra au stick droit (présentation locale, pas de simulation).
func gamepad_look(delta: float) -> void:
	if Input.mouse_mode != Input.MOUSE_MODE_CAPTURED or look_suspended or blocked > 0:
		return
	var v := Input.get_vector("look_left", "look_right", "look_up", "look_down")
	if v.length_squared() < 0.0001:
		return
	var sens := float(hero.call("_setting_gameplay", "gamepad_sensitivity", 2.6))
	var assist: Dictionary = hero.call("gamepad_aim_assist", v.length(), delta)
	sens *= float(assist.get("slow", 1.0))
	hero.call("_rotate_camera", -v.x * sens * delta, -v.y * sens * delta)
	var nudge: Vector2 = assist.get("pull", Vector2.ZERO)
	if nudge != Vector2.ZERO:
		hero.call("nudge_camera", nudge.x, nudge.y)


## Construit le paquet du tick et vide les appuis mémorisés.
func build_frame(tick: int, yaw: float) -> RefCounted:
	if blocked > 0:
		# Menu au premier plan : trame neutre, et rien de ce qui a été appuyé avant ne part après la fermeture
		_pending = 0
		_attack_down = false
		return InputFrame.make(tick, Vector2.ZERO, yaw, 0, 0)
	var buttons := _pending
	_pending = 0
	var move := Input.get_vector("move_left", "move_right", "move_forward", "move_back")
	_attack_down = _attack_down and Input.is_action_pressed("attack")
	var held := InputFrame.ATTACK if _attack_down else 0
	return InputFrame.make(tick, move, yaw, buttons, held)
