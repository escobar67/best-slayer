extends SceneTree
## Explosion du Pétard vue depuis la caméra de jeu, à plusieurs instants (arcs plats au sol, juge visuel PvP du
## 2026-12-16 : « arc orange plat au sol, croissants plats »). Mêmes appels que `petard.gd > _explode`.
## Lancer (Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1280x720 --fixed-fps 60 -s res://tools/qa/capture_petard_explosion.gd -- <dossier> <nom>
## Images : <dossier>/explosion-<t>-<nom>.jpg pour t = 3, 8, 15, 24, 36 images après l'explosion, à 5 m et à 9 m.
const Fx := preload("res://src/core/fx.gd")

var _out := ""
var _tag := "apres"


func _initialize() -> void:
	var a := OS.get_cmdline_user_args()
	_out = a[0]
	_tag = a[1] if a.size() > 1 else "apres"
	DirAccess.make_dir_recursive_absolute(_out)
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	img.save_jpg(_out + "/%s-%s.jpg" % [name, _tag], 0.9)
	print("SHOT ", name, " ", _tag)


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(14)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	await _wait(40)
	for dist: float in [5.0, 9.0]:
		var boom := player.global_position + fwd * dist + Vector3.UP * 0.1
		Fx.ring(arena, boom, 3.0, Color(1.0, 0.55, 0.12, 0.95))
		Fx.explosion(arena, boom, 3.0)
		var done := 0
		for t: int in [3, 8, 15, 24, 36]:
			await _wait(t - done - 1)
			done = t
			await _shot("explosion-%dm-%02d" % [int(dist), t])
		await _wait(120)
	quit(0)
