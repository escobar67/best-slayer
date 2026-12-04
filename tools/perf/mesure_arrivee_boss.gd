extends SceneTree
## Mesure du coût de l'arrivée de chaque boss (à-coups de 110 à 215 ms vus par `tests/perf/partie_chargee.gd`, #179).
## Charge la vraie arène, laisse la partie s'installer, puis fait entrer chaque boss par `WaveManager._spawn_boss` et
## chronomètre : récupération de la scène, `instantiate`, `add_child` (`_ready`), puis les 30 images qui suivent.
## Usage (sans écran, temps CPU seulement) :
##   godot --headless --path . -s res://tools/perf/mesure_arrivee_boss.gd [-- contremaitre mere_crachat …]
## Avec rendu (coût de la première image, shaders) : sans --headless, sur le PC (sous xvfb-run, le rendu logiciel
## met environ une seconde par image : seuls les temps CPU de `_spawn_boss` y ont un sens).
## Lecture (2026-12-04) : sans rendu, « scène » = chargement direct de la scène du boss (75 à 330 ms), car le
## préchargement en tâche de fond y est coupé (`LoadPolicy`) ; avec rendu, elle est déjà prête (0 ms).

var _arena: Node
var _wm: Node


func _initialize() -> void:
	_run.call_deferred()


func _frame_ms() -> float:
	var t := Time.get_ticks_usec()
	await process_frame
	return float(Time.get_ticks_usec() - t) / 1000.0


func _run() -> void:
	var ids: Array = Array(OS.get_cmdline_user_args())
	if ids.is_empty():
		ids = ["contremaitre", "mere_crachat", "grand_recycleur"]
	_arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	root.add_child(_arena)
	for i in 120:
		await process_frame
	_wm = _arena.get_node("WaveManager")
	print("MESURE arrivée des boss — ", "avec rendu" if DisplayServer.get_name() != "headless" else "sans rendu")
	for id: String in ids:
		await _measure(str(id))
	print("FIN")
	quit()


func _measure(id: String) -> void:
	var path: String = _wm.BOSSES[id]
	var t0 := Time.get_ticks_usec()
	var scene: PackedScene = _wm.call("_boss_scene", path)
	var t1 := Time.get_ticks_usec()
	var probe := scene.instantiate() as Node3D
	var t2 := Time.get_ticks_usec()
	probe.position = Vector3(0, -50, 0)
	_wm.add_child(probe)
	var t2b := Time.get_ticks_usec()
	probe.free()
	print("  %s : add_child seul (_ready) %.1f ms" % [id, (t2b - t2) / 1000.0])
	# Arrivée réelle (instantiate + add_child + signaux + son), image par image ensuite
	var t3 := Time.get_ticks_usec()
	_wm.set("_boss_is_final", false)
	_wm.call("_spawn_boss", id, 1.0, 1.0, 1)
	var t4 := Time.get_ticks_usec()
	var frames: Array[float] = []
	for i in 30:
		frames.append(await _frame_ms())
	var worst := 0.0
	for f in frames:
		worst = maxf(worst, f)
	print("%s : scène %.1f ms | instantiate seul %.1f ms | _spawn_boss %.1f ms | images suivantes : 1re %.1f, 2e %.1f, 3e %.1f, pire des 30 %.1f ms" % [
		id, (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, (t4 - t3) / 1000.0, frames[0], frames[1], frames[2], worst])
	var boss := _wm.get("boss") as Node
	if is_instance_valid(boss):
		boss.queue_free()
	_wm.set("boss", null)
	for i in 20:
		await process_frame
