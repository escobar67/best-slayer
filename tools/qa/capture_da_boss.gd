extends SceneTree
## Direction artistique globale (2026-12-14, design/art/direction-artistique.md § 12, lot boss) : avant / après de la
## matière des boss depuis la caméra de jeu, à La Fonderie. Chaque boss est posé devant le héros, figé, trois quarts
## face, avec un Tank et un Faucheur à côté pour juger la « matière commune » de la famille des machines.
## Forward+ (Vulkan logiciel) :
##   export VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_da_boss.gd -- <suffixe> [boss ...]
## « Avant » = le rendu de `bosses.json > <boss> > model` tel qu'il était ; « après » = les réglages de la DA.
## Fichiers : production/qa/evidence/da-globale-2026-12-14/boss-<boss>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const OUT := "res://production/qa/evidence/da-globale-2026-12-14/"
const SCENES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"astrarique": "res://src/gameplay/bosses/astrarique.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
}
## Témoins de la famille posés à gauche du boss : type, scène, distance devant le héros (m), décalage latéral (m).
const WITNESSES := [
	["res://src/gameplay/enemies/tank.tscn", 7.0, -4.2],
	["res://src/gameplay/enemies/enemy.tscn", 5.5, -2.4],
]
const DISTANCE := 13.0
var _suffix := "apres"
var _ids: Array = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_ids = args.slice(1) if args.size() > 1 else SCENES.keys()
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _face(node: Node3D, target: Vector3, offset: float) -> void:
	var body := node.get_node_or_null("Body") as Node3D
	if body == null:
		return
	var to := target - node.global_position
	body.rotation.y = atan2(-to.x, -to.z) + offset


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var opts := root.get_node_or_null("Settings")
	if opts != null and opts.get("gameplay") is Dictionary:
		(opts.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	Rng.begin_match(7)
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("map", "fonderie")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	await _wait(60)
	var arena := current_scene
	var waves := arena.find_child("WaveManager", true, false)
	if waves != null:
		waves.set_physics_process(false)
		waves.set_process(false)
	for e: Node in get_nodes_in_group("enemy"):
		e.queue_free()
	var hero := get_first_node_in_group("player") as Node3D
	hero.set("hub_mode", true)
	var cam := hero.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var side := fwd.cross(Vector3.UP)
	var witnesses: Array[Node3D] = []
	for w: Array in WITNESSES:
		var e := (load(w[0]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 50.0)
		arena.add_child(e)
		e.global_position = hero.global_position + fwd * float(w[1]) + side * float(w[2])
		witnesses.append(e)
	await _wait(3)
	for e in witnesses:
		e.set_physics_process(false)
		_face(e, hero.global_position, 0.4)
	for id: String in _ids:
		var boss := (load(SCENES[id]) as PackedScene).instantiate() as Node3D
		arena.add_child(boss)
		boss.global_position = hero.global_position + fwd * DISTANCE + side * 2.0
		boss.set_physics_process(false)
		# L'apparition (Faille, porte, saut) doit être finie : le boss est photographié au repos
		var intro := float((GameData.get_domain("bosses").get(id, {}) as Dictionary).get("intro_time", 4.0))
		await create_timer(intro + 2.5).timeout
		_face(boss, hero.global_position, 0.45)
		await _wait(8)
		var img := root.get_viewport().get_texture().get_image()
		img.convert(Image.FORMAT_RGB8)
		var file := "boss-%s-%s.jpg" % [id, _suffix]
		print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))
		boss.queue_free()
		await _wait(4)
	quit()
