extends SceneTree
## Captures du curseur de visée (2026-12-02) depuis la caméra de jeu : groupe d'ennemis figés devant le héros, curseur
## au repos, après deux coups (le prochain est le finisher), caméra tournée de 35°, et gros plan ×2 autour du curseur.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --fixed-fps 30 -s res://tools/qa/capture_curseur_visee.gd -- <héros>
## Sortie : production/qa/evidence/curseur-visee-2026-12-02/<héros>-<n°>-<moment>.jpg

const OUT := "res://production/qa/evidence/curseur-visee-2026-12-02/"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 3.0, -1.2], ["faucheur", 3.4, 1.3], ["tank", 5.6, 0.4], ["tireur", 8.0, -2.4],
	["petard", 6.4, 2.6]]

var _hero := "fantassin"
var _player: Node3D
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _cursor() -> Control:
	for n in current_scene.find_children("AimCursor", "Control", true, false):
		return n as Control
	return null


func _shot(name: String) -> void:
	await process_frame
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	var c := _cursor()
	var info := ""
	if c != null:
		var p: Vector2 = c.call("screen_position")
		info = "curseur=(%d,%d) alpha=%.2f" % [int(p.x), int(p.y), float(c.call("shown_alpha"))]
		# Gros plan ×2 autour du curseur (320×180 → 640×360), pour juger le trait
		var vp := Vector2(img.get_size()) / root.get_viewport().get_visible_rect().size
		var center := Vector2i(p * vp)
		var rect := Rect2i(center - Vector2i(160, 90), Vector2i(320, 180)).intersection(Rect2i(Vector2i.ZERO, img.get_size()))
		var crop := img.get_region(rect)
		crop.resize(rect.size.x * 2, rect.size.y * 2, Image.INTERPOLATE_LANCZOS)
		crop.save_jpg(ProjectSettings.globalize_path(OUT + "%s-%02d-%s-zoom.jpg" % [_hero, _n, name]), 0.9)
	img.resize(1280, 720, Image.INTERPOLATE_LANCZOS)
	var file := "%s-%02d-%s.jpg" % [_hero, _n, name]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85), " ", info)


func _press(buttons: int, held := 0) -> void:
	_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), buttons, held))


func _tap(buttons: int) -> void:
	_press(buttons)
	await process_frame
	_press(0)


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	(root.get_node("Settings").get("gameplay") as Dictionary)["aim_cursor"] = true
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	cam.make_current()
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 60.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
	await _frames(4)
	for e in get_nodes_in_group("enemy"):
		e.set_physics_process(false)
	await _frames(15)
	await _shot("repos")
	# Deux coups : le prochain clic sera le finisher (curseur doublé / resserré, plus marqué)
	await _tap(InputFrame.ATTACK)
	await _frames(10)
	await _tap(InputFrame.ATTACK)
	await _frames(9)
	await _shot("finisher-pret")
	await _frames(40)
	# Caméra tournée de 35° : le curseur suit la direction de la caméra
	(_player.get("pivot") as Node3D).rotation.y += deg_to_rad(35.0)
	await _frames(12)
	await _shot("camera-tournee")
	quit()
