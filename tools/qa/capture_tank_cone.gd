extends SceneTree
## Capture de l'audit du 2026-12-04, point 25 depuis la caméra de jeu : un Tank prépare son coup face au héros.
## Image 1 : début de préparation (cône rouge au sol, portée réelle). Image 2 : après le verrouillage
## (`turn_lock_fraction`), le héros est passé sur le flanc ; le Tank et son cône restent dans l'axe d'origine.
##   xvfb-run -a godot --path . --rendering-driver opengl3 --audio-driver Dummy -s res://tools/qa/capture_tank_cone.gd

const OUT := "res://production/qa/evidence/"
const WINDUP := 2


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	for i in 12:
		await process_frame
	var arena := current_scene
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	var hero := get_first_node_in_group("player") as Node3D
	hero.set("hub_mode", true)
	hero.set("invulnerable", true)
	var cam := hero.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var side := cam.global_basis.x
	side.y = 0.0
	side = side.normalized()
	var e := (load("res://src/gameplay/enemies/tank.tscn") as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 50.0)
	arena.add_child(e)
	e.global_position = hero.global_position + fwd * 2.3
	var shots: Array[Image] = []
	var moved := false
	for k in 900:
		await physics_frame
		if int(e.get("ai_phase")) != WINDUP:
			continue
		var windup := float(e.get("_windup"))
		var t := float(e.get("phase_time")) / maxf(windup, 0.01)
		if shots.size() == 0 and t >= 0.3:
			await process_frame
			shots.append(root.get_viewport().get_texture().get_image())
			hero.global_position = hero.global_position + side * 2.4   # le héros contourne par le flanc
			moved = true
		elif moved and shots.size() == 1 and t >= 0.9:
			await process_frame
			shots.append(root.get_viewport().get_texture().get_image())
			break
	var w := shots[0].get_width()
	var h := shots[0].get_height()
	var sheet := Image.create(w * shots.size(), h, false, Image.FORMAT_RGB8)
	for i in shots.size():
		shots[i].convert(Image.FORMAT_RGB8)
		sheet.blit_rect(shots[i], Rect2i(0, 0, w, h), Vector2i(i * w, 0))
	var mark: Variant = e.call("telegraph_mark")
	var file := "tank-cone-verrou-2026-12-04.jpg"
	print("SHOT ", file, " ", sheet.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85), " images=", shots.size(),
			" portee=", e.call("slam_reach"), " cone=", mark != null)
	quit()
