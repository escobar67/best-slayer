extends Node
## Feedback visuel local (ADR-0005, GDD Feedback & juice).
## Arrêt sur image : fige l'AFFICHAGE des nœuds visuels donnés (corps, caméra) pendant la durée —
## la simulation continue (aucun Engine.time_scale). Les arrêts se prolongent au plus long, sans
## s'additionner, et ne dépassent pas 120 ms gelées par seconde. Désactivable dans les options.

const GameData := preload("res://src/core/game_data.gd")

var cfg := {}
var enabled := true
## node_id -> {node, local: Transform3D, end_ms}
var _frozen := {}
var _history: Array = []  # [start_ms, duration_ms]


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	cfg = GameData.get_domain("feedback")


func ms(kind: String) -> int:
	return int((cfg.get("hitstop_ms", {}) as Dictionary).get(kind, 45))


## Fige l'affichage de `nodes` pendant `duration_ms`.
func hitstop(duration_ms: int, nodes: Array) -> void:
	if not enabled or duration_ms <= 0:
		return
	var now := Time.get_ticks_msec()
	# Budget glissant : au plus N ms gelées par fenêtre de 1 s
	_history = _history.filter(func(h: Array) -> bool: return int(h[0]) > now - 1000)
	var used := 0
	for h: Array in _history:
		used += int(h[1])
	var budget := int(cfg.get("hitstop_budget_ms_per_s", 120))
	var allowed := mini(duration_ms, budget - used)
	if allowed <= 0:
		return
	_history.append([now, allowed])
	for n in nodes:
		var node := n as Node3D
		if node == null or not is_instance_valid(node):
			continue
		var id := node.get_instance_id()
		if _frozen.has(id):
			_frozen[id]["end"] = maxi(int(_frozen[id]["end"]), now + allowed)
			continue
		var local := node.transform
		var glob := node.global_transform
		node.top_level = true
		node.global_transform = glob
		_frozen[id] = {"node": node, "local": local, "end": now + allowed}


func _process(_delta: float) -> void:
	if _frozen.is_empty():
		return
	var now := Time.get_ticks_msec()
	for id in _frozen.keys():
		var entry: Dictionary = _frozen[id]
		if not is_instance_valid(entry["node"]):
			_frozen.erase(id)
			continue
		var node := entry["node"] as Node3D
		if now >= int(entry["end"]):
			node.top_level = false
			node.transform = entry["local"]
			_frozen.erase(id)


## Libère tout (changement de scène)
func release_all() -> void:
	for id in _frozen.keys():
		var entry: Dictionary = _frozen[id]
		if is_instance_valid(entry["node"]):
			var node := entry["node"] as Node3D
			node.top_level = false
			node.transform = entry["local"]
	_frozen.clear()
