extends SceneTree
## Sonde : chaque point candidat de porte est-il libre (même test que WaveManager._spawn_floor_free) ?
## godot --headless --path . -s res://tools/qa/probe_gate_points.gd

const SCENES := {
	"cour": "res://src/levels/arena/arena.tscn",
	"radome": "res://src/levels/radome/radome_arena.tscn",
}

func _initialize() -> void:
	_run.call_deferred()

func _run() -> void:
	for id: String in SCENES:
		var arena: Node = (load(SCENES[id]) as PackedScene).instantiate()
		root.add_child(arena)
		for i in 6:
			await physics_frame
		var wm: Node = _find(arena)
		var r := 24.0 if id == "cour" else 25.0
		for k in 8:
			var a := k * TAU / 8.0
			var p := Vector3(sin(a) * r, 0.0, -cos(a) * r).snapped(Vector3(0.01, 0.01, 0.01))
			var free := bool(wm.call("_spawn_floor_free", p)) if wm else false
			var ok2 := 0
			for dx in [-2.0, 0.0, 2.0]:
				for dz in [-2.0, 0.0, 2.0]:
					if wm and bool(wm.call("_spawn_floor_free", p + Vector3(dx, 0, dz))):
						ok2 += 1
			print("%s %s free=%s around=%d/9" % [id, p, free, ok2])
		arena.queue_free()
		await process_frame
	quit()

func _find(n: Node) -> Node:
	if n.has_method("_spawn_floor_free"):
		return n
	for c in n.get_children():
		var f := _find(c)
		if f:
			return f
	return null
