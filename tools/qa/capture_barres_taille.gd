extends SceneTree
## Barres de vie d'ennemis à taille fixe à l'écran (2026-11-23) : ennemis figés de 2,5 à 22 m devant la caméra de jeu,
## barres entamées. « avant » rend les barres en perspective (bornes coupées), « apres » avec les bornes des données.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution 1920x1080 -s res://tools/qa/capture_barres_taille.gd -- <avant|apres> [dossier]

const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m), part de vie]
const GROUP := [["faucheur", 1.6, 0.9, 0.55], ["tank", 3.0, -1.6, 0.7], ["faucheur", 6.0, 1.8, 0.3],
	["tireur", 10.0, -3.0, 0.8], ["petard", 15.0, 2.0, 0.45], ["faucheur", 22.0, -1.0, 0.6]]

var _mode := "apres"
var _out := "res://production/qa/evidence/"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_mode = args[0]
	if args.size() > 1:
		_out = args[1].trim_suffix("/") + "/"
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	var waves := arena.get_node_or_null("WaveManager")
	if waves:
		waves.set_physics_process(false)
		waves.set_process(false)
	var player := get_first_node_in_group("player") as Node3D
	var cam := player.get("camera") as Camera3D
	await _wait(30)
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	var origin := cam.global_position
	origin.y = player.global_position.y
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		arena.add_child(e)
		e.global_position = origin + fwd * float(entry[1]) + right * float(entry[2])
		e.set_physics_process(false)
		e.set_process(false)
		var bar := e.get_node("HealthBar3D") as MeshInstance3D
		bar.call("set_ratio", float(entry[3]))
		if _mode == "avant":
			(bar.material_override as ShaderMaterial).set_shader_parameter(&"max_px", 0.0)
	await _wait(20)
	var img := root.get_viewport().get_texture().get_image()
	var path := _out + "barres-taille-%s-2026-11-23.png" % _mode
	if path.begins_with("res://"):
		path = ProjectSettings.globalize_path(path)
	print("SHOT ", path.get_file(), " ", img.save_png(path))
	quit()
