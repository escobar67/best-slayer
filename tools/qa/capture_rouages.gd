extends SceneTree
## Gros plan sur les scies d'épaule du Grand Recycleur (retour de Juan David, 2026-12-11) : seule la scie tourne,
## l'épaule reste fixe, et les petites étincelles augmentent avec la vitesse. Le boss est posé devant le héros (sans
## IA), une caméra libre cadre l'épaule droite ; images au régime de base puis pendant le clip des Scies.
## Linux : VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path .
##   --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_rouages.gd -- v1
## Planche : production/qa/evidence/assemblage-recycleur-2026-12-11/rouages-planche-<suffixe>.jpg

const OUT := "res://production/qa/evidence/assemblage-recycleur-2026-12-11/"
const SCENE := "res://src/gameplay/bosses/grand_recycleur.tscn"

var _suffix := "v1"
var _shots: Array[Image] = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	_shots.append(img)
	print("SHOT ", label)


func _run() -> void:
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		var video := settings.get("video") as Dictionary
		video["render_look"] = 1
		video["fx_quality"] = 2
		video["ssao"] = true
		video["glow"] = true
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	var pcam := player.get("camera") as Camera3D
	var fwd := -pcam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var boss := (load(SCENE) as PackedScene).instantiate() as Node3D
	arena.add_child(boss)
	boss.global_position = player.global_position + fwd * 9.0
	boss.set_physics_process(false)
	# L'arrivée (assemblage) cache le modèle jusqu'à la jonction : on attend qu'elle soit finie
	await create_timer(6.5).timeout
	var body := boss.get_node("Body") as Node3D
	body.rotation.y = atan2(fwd.x, fwd.z) + 0.5
	var model := body.get_node("Model")
	var sk := _find_skeleton(model)
	var bone := sk.find_bone("saw_R")
	var cam := Camera3D.new()
	cam.fov = 40.0
	arena.add_child(cam)
	cam.current = true
	var anim := model.get("player") as AnimationPlayer
	var saw_clip := ""
	for c: String in anim.get_animation_list():
		print("CLIP ", c)
		if saw_clip == "" and (c.contains("saw") or c.contains("scie")) and c.begins_with("attack_"):
			saw_clip = c
	var rouages: Node = model.get("_rouages")
	# Régime de base : 4 images
	for i in 4:
		await create_timer(0.18).timeout
		_frame(cam, sk, bone, boss)
		await _shot("base-%d rpm=%.0f" % [i, rouages.call("rpm_of", 1) if rouages else 0.0])
	# Les Scies : le clip fait monter le régime
	if saw_clip != "":
		model.call("_play", saw_clip, 1.0, true)
		model.set_process(false)
		for i in 8:
			await create_timer(0.07).timeout
			_frame(cam, sk, bone, boss)
			await _shot("%s-%d rpm=%.0f" % [saw_clip, i, rouages.call("rpm_of", 1) if rouages else 0.0])
	_sheet()
	quit()


func _frame(cam: Camera3D, sk: Skeleton3D, bone: int, boss: Node3D) -> void:
	var at := (sk.global_transform * sk.get_bone_global_pose(bone)).origin
	var out := (at - boss.global_position)
	out.y = 0.0
	out = out.normalized()
	cam.global_position = at + out * 4.6 + Vector3.UP * 1.4 + out.cross(Vector3.UP) * 1.8
	cam.look_at(at, Vector3.UP)


func _find_skeleton(n: Node) -> Skeleton3D:
	if n is Skeleton3D:
		return n
	for c in n.get_children():
		var s := _find_skeleton(c)
		if s != null:
			return s
	return null


func _sheet() -> void:
	if _shots.is_empty():
		return
	var w := 640
	var h := int(w * float(_shots[0].get_height()) / _shots[0].get_width())
	var cols := 4
	var rows := ceili(_shots.size() / float(cols))
	var sheet := Image.create(w * cols, h * rows, false, Image.FORMAT_RGB8)
	for i in _shots.size():
		var img := _shots[i]
		img.convert(Image.FORMAT_RGB8)
		img.resize(w, h, Image.INTERPOLATE_LANCZOS)
		sheet.blit_rect(img, Rect2i(0, 0, w, h), Vector2i((i % cols) * w, (i / cols) * h))
	var path := ProjectSettings.globalize_path(OUT + "rouages-planche-%s.jpg" % _suffix)
	print("SHEET ", path, " ", sheet.save_jpg(path, 0.9))
