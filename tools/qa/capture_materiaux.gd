extends SceneTree
## Audit visuel 2026-12-03, lot 7 (placeholders et matériaux) : boss et épave du Convoi Écrasé vus depuis la caméra de
## jeu, dans l'arène, pour comparer avant / après. Boss au repos de trois quarts, à distance de combat (14 m) puis de
## près (8 m) ; épave posée à 7 m devant le héros.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_materiaux.gd -- <avant|apres> [contremaitre mere_crachat grand_recycleur astrarique convoi]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_materiaux.gd -- apres
## Sortie : production/qa/evidence/materiaux-2026-12-03/<sujet>-<distance>-<suffixe>.jpg

const OUT := "res://production/qa/evidence/materiaux-2026-12-03/"
const MODEL := "res://assets/models/props/prp_convoi_epave.glb"
const SCENES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
	"astrarique": "res://src/gameplay/bosses/astrarique.tscn",
}

var _suffix := "apres"
var _ids: Array = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_ids = args.slice(1) if args.size() > 1 else SCENES.keys() + ["convoi"]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%s.jpg" % [name, _suffix]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.92))


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	for id: String in _ids:
		if id == "convoi":
			var wreck: Node3D = load("res://src/gameplay/events/event_director.gd").call("convoy_visual", "" if _suffix == "avant" else MODEL)
			arena.add_child(wreck)
			wreck.global_position = player.global_position + fwd * 7.0
			wreck.rotation.y = atan2(fwd.x, fwd.z) + 0.9
			await create_timer(0.4).timeout
			await _shot("convoi-7m")
			wreck.global_position = player.global_position + fwd * 4.5
			await _shot("convoi-4m")
			wreck.queue_free()
			continue
		var boss := (load(SCENES[id]) as PackedScene).instantiate() as Node3D
		arena.add_child(boss)
		boss.set_physics_process(false)
		for dist: float in [14.0, 8.0]:
			boss.global_position = player.global_position + fwd * dist + fwd.cross(Vector3.UP) * 1.2
			await create_timer(0.5).timeout
			var to := player.global_position - boss.global_position
			(boss.get_node("Body") as Node3D).rotation.y = atan2(-to.x, -to.z) + 0.45   # trois quarts face
			await create_timer(0.3).timeout
			await _shot("%s-%dm" % [id, int(dist)])
		boss.queue_free()
		await _wait(3)
	quit()
