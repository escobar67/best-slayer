extends SceneTree
## Cherche, pour chaque arène, 8 points de porte à l'intérieur (portes « un peu partout », 2026-12-20) : sol libre autour
## (même test que WaveManager._spawn_floor_free, 9 sondes sur ±2 m), à `spawn_clear` m des îlots de décor et à plus de
## 3,5 m des socles (Fonderie). Un point par direction (22,5° + k × 45°), rayon le plus proche de 12 m.
## godot --headless --path . -s res://tools/qa/probe_gate_points.gd

const FonderieIslands := preload("res://src/levels/fonderie/fonderie_islands.gd")
const FonderieTerrain := preload("res://src/levels/fonderie/fonderie_terrain.gd")
const GameData := preload("res://src/core/game_data.gd")

const SCENES := {
	"cour": ["res://src/levels/arena/arena.tscn", ""],
	"radome": ["res://src/levels/radome/radome_arena.tscn", "arena_radome"],
	"fonderie": ["res://src/levels/fonderie/fonderie_arena.tscn", "arena_fonderie"],
}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	for id: String in SCENES:
		var arena: Node = (load(SCENES[id][0]) as PackedScene).instantiate()
		root.add_child(arena)
		for i in 6:
			await physics_frame
		var wm: Node = _find(arena)
		var islands: Array[Dictionary] = []
		var plinths: Array = []
		var clear := 0.0
		if SCENES[id][1] != "":
			var data: Dictionary = GameData.get_domain(SCENES[id][1])
			islands = FonderieIslands.islands_from(data)
			clear = float(data["islands"]["spawn_clear"]) + 0.5
			if id == "fonderie":
				plinths = FonderieTerrain.plinths_from(data)
		var picks: Array = []
		for k in 8:
			var best := Vector2.INF
			var best_score := INF
			for r10 in range(95, 181, 5):
				var r := r10 / 10.0
				for da in range(-21, 22, 3):
					var a := deg_to_rad(22.5 + k * 45.0 + da)
					var p := Vector2(sin(a) * r, -cos(a) * r)
					if not _ok(wm, p, islands, clear, plinths):
						continue
					var score := absf(r - 12.0) + absf(da) * 0.1
					if score < best_score:
						best_score = score
						best = p
			picks.append(best.snapped(Vector2(0.01, 0.01)))
		print("POINTS %s %s" % [id, picks])
		arena.queue_free()
		await process_frame
	quit()


func _ok(wm: Node, p: Vector2, islands: Array[Dictionary], clear: float, plinths: Array) -> bool:
	for i in islands:
		if FonderieIslands.footprint_distance(i, p) < clear:
			return false
	if plinths.size() > 0 and p.distance_to(Vector2(0.0, 9.0)) < 6.0:
		return false   # départ du héros à la Fonderie
	for pl: Dictionary in plinths:
		if p.distance_to(pl["pos"]) - float(pl["radius"]) <= 3.5:
			return false
	for dx in [-2.0, 0.0, 2.0]:
		for dz in [-2.0, 0.0, 2.0]:
			if not bool(wm.call("_spawn_floor_free", Vector3(p.x + dx, 0.0, p.y + dz))):
				return false
	return true


func _find(n: Node) -> Node:
	if n.has_method("_spawn_floor_free"):
		return n
	for c in n.get_children():
		var f := _find(c)
		if f:
			return f
	return null
