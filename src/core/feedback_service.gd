extends Node
## Feedback visuel local (autoload « Feedback », ADR-0005, GDD Feedback & juice).
## Purement présentation : n'écrit JAMAIS dans la simulation, ne touche pas Engine.time_scale et ne consomme aucun
## flux de hasard de gameplay. Les décisions (cumul des arrêts, trauma) vivent dans des modèles purs testés :
##   - HitstopModel (R6, F3) : arrêts prolongés au plus long, plafond glissant 120 ms/s ;
##   - ShakeModel (R7, F2)   : trauma plafonné à 1, s'atténue au carré, roulis ≤ 2°.
##
## Exemple :
##   Feedback.hitstop(Feedback.ms("heavy"), [hero_body, camera, enemy_body])
##   Feedback.shake(Feedback.trauma("explosion"), self)   # ignoré si `self` est un héros non local (R9)

const GameData := preload("res://src/core/game_data.gd")
const HitstopModel := preload("res://src/core/feedback/hitstop_model.gd")
const ShakeModel := preload("res://src/core/feedback/shake_model.gd")

## Contenu de assets/data/feedback.json (lecture seule).
var cfg := {}
## Arrêt sur image actif (réglage « Arrêt sur image », options > jeu).
var enabled := true
var _hitstop: RefCounted
var _roll: RefCounted
## node_id -> {node, local: Transform3D}
var _frozen := {}
var _roll_camera: Camera3D = null


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	cfg = GameData.get_domain("feedback")
	_hitstop = HitstopModel.new(int(cfg.get("hitstop_budget_ms_per_s", 120)))
	_roll = ShakeModel.new(float(cfg.get("shake_max_offset", 0.35)), float(cfg.get("shake_max_roll_deg", 2.0)),
			float(cfg.get("shake_decay_per_s", 2.5)))


## Durée d'arrêt (ms) d'un type de coup : "hit", "heavy", "hurt", "ultimate".
func ms(kind: String) -> int:
	return int((cfg.get("hitstop_ms", {}) as Dictionary).get(kind, 45))


## Trauma d'un type d'événement : "hit", "finisher", "explosion", "hurt", "save".
func trauma(kind: String) -> float:
	return float((cfg.get("shake", {}) as Dictionary).get(kind, 0.25))


## Fige l'affichage de `nodes` (Node3D visuels : corps, caméra) pendant `duration_ms`. La simulation continue :
## seuls les transforms affichés sont gelés (top_level), puis restaurés.
func hitstop(duration_ms: int, nodes: Array) -> void:
	if not enabled or duration_ms <= 0:
		return
	var now := Time.get_ticks_msec()
	_hitstop.request(now, duration_ms)
	if not _hitstop.is_frozen(now):
		return  # budget épuisé et aucun gel en cours
	for n in nodes:
		var node := n as Node3D
		if node == null or not is_instance_valid(node) or _frozen.has(node.get_instance_id()):
			continue
		var local := node.transform
		var glob := node.global_transform
		node.top_level = true
		node.global_transform = glob
		_frozen[node.get_instance_id()] = {"node": node, "local": local}


## Variante en ticks de simulation (Combat F9) : convertie à 60 Hz.
func hitstop_ticks(ticks: int, nodes: Array) -> void:
	hitstop(int(round(ticks * 1000.0 / 60.0)), nodes)


## Ajoute du trauma à l'écran LOCAL. `source` = nœud qui cause l'effet : si c'est un héros qui n'est pas le
## héros local (coéquipier), mon écran ne tremble pas (R9).
func shake(amount: float, source: Node = null) -> void:
	var hero := local_hero()
	if hero == null or amount <= 0.0:
		return
	if source != null and source != hero and source.is_in_group("player"):
		return
	if hero.has_method("add_shake"):
		hero.call("add_shake", amount)


## Héros contrôlé sur cette machine (le premier du groupe « player » en solo).
func local_hero() -> Node3D:
	for h in get_tree().get_nodes_in_group("player"):
		if not h.has_method("is_local") or bool(h.call("is_local")):
			return h as Node3D
	return null


func is_frozen() -> bool:
	return _hitstop.is_frozen(Time.get_ticks_msec())


func _process(_delta: float) -> void:
	var now := Time.get_ticks_msec()
	if not _frozen.is_empty() and not _hitstop.is_frozen(now):
		release_all()
	_apply_roll(now)


## Roulis de caméra (F2, ≤ 2°) dérivé du trauma du héros local ; le héros garde les décalages h/v.
func _apply_roll(now: int) -> void:
	var hero := local_hero()
	if hero == null or not ("_shake" in hero) or not ("camera" in hero):
		return
	var cam := hero.get("camera") as Camera3D
	if cam == null or not is_instance_valid(cam) or _frozen.has(cam.get_instance_id()):
		return
	_roll_camera = cam
	_roll.trauma = clampf(float(hero.get("_shake")), 0.0, 1.0)
	var strength := float(hero.get("shake_strength")) / maxf(float(cfg.get("shake_max_offset", 0.35)), 0.001)
	cam.rotation_degrees.z = _roll.offset(now / 1000.0, strength).z


## Libère tout (changement de scène, fin d'un arrêt).
func release_all() -> void:
	for id in _frozen.keys():
		var entry: Dictionary = _frozen[id]
		if is_instance_valid(entry["node"]):
			var node := entry["node"] as Node3D
			node.top_level = false
			node.transform = entry["local"]
	_frozen.clear()
