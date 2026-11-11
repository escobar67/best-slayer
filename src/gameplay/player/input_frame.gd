extends RefCounted
## Paquet d'entrées d'UN héros pour UN tick (ADR-0010, GDD Contrôleur R8).
## Produit par `LocalInput` pour le héros local ; c'est la seule chose que la simulation du contrôleur lit.
## Les boutons sont des FRONTS (pressé depuis le tick précédent) : la mémoire d'entrée est gérée par le contrôleur, en ticks.
## Sérialisable (`to_dict` / `from_dict`) pour l'envoi au serveur et le rejeu.

var tick := 0
## Direction d'entrée, longueur ≤ 1 (x = droite, y = arrière, comme Input.get_vector)
var move := Vector2.ZERO
## Lacet de la caméra au moment de l'entrée (radians) : la direction est relative à la caméra (F1)
var camera_yaw := 0.0
var jump := false
var dash := false
var attack := false
var skill := false
var ultimate := false


## Fabrique (les tests et les rejeux construisent leurs paquets avec elle).
static func make(at_tick: int, move_dir: Vector2 = Vector2.ZERO, yaw := 0.0, buttons: Dictionary = {}) -> RefCounted:
	var f: RefCounted = (load("res://src/gameplay/player/input_frame.gd") as GDScript).new()
	f.tick = at_tick
	f.move = move_dir.limit_length(1.0)
	f.camera_yaw = yaw
	for key: String in ["jump", "dash", "attack", "skill", "ultimate"]:
		f.set(key, bool(buttons.get(key, false)))
	return f


func has_any_button() -> bool:
	return jump or dash or attack or skill or ultimate


func to_dict() -> Dictionary:
	return {"tick": tick, "mx": move.x, "my": move.y, "yaw": camera_yaw,
		"b": int(jump) | int(dash) << 1 | int(attack) << 2 | int(skill) << 3 | int(ultimate) << 4}


static func from_dict(d: Dictionary) -> RefCounted:
	var b := int(d.get("b", 0))
	return make(int(d.get("tick", 0)), Vector2(float(d.get("mx", 0.0)), float(d.get("my", 0.0))),
		float(d.get("yaw", 0.0)), {"jump": b & 1 != 0, "dash": b & 2 != 0, "attack": b & 4 != 0,
		"skill": b & 8 != 0, "ultimate": b & 16 != 0})
