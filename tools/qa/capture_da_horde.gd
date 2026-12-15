extends SceneTree
## Direction artistique globale (2026-12-14, design/art/direction-artistique.md) : avant / après de la matière des
## ennemis depuis la caméra de jeu. Une horde figée (2 Faucheurs, 2 Tireurs, 2 Tanks, 2 Pétards, 1 Fissureur) posée
## devant le héros à La Fonderie, mêmes places à chaque passage (pas d'aléa), puis une vue entière et un gros plan.
## Forward+ (Vulkan logiciel) pour juger lumière et matières :
##   export VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_da_horde.gd -- <suffixe> [carte=<id>]
## « Avant » = `enemies.json > look > enabled` à false le temps de la capture (les données chargées sont en lecture seule).
## Fichiers : production/qa/evidence/da-globale-2026-12-14/horde-<carte>-<vue>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const OUT := "res://production/qa/evidence/da-globale-2026-12-14/"
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
	"fissureur": "res://src/gameplay/enemies/fissureur.tscn",
}
## Placement : type, distance devant le héros (m), décalage latéral (m), angle du corps (rad, 0 = face au héros).
const HORDE := [
	["tank", 7.5, -2.6, 0.5], ["faucheur", 5.0, -1.2, 0.3], ["faucheur", 6.2, 1.4, -0.4],
	["petard", 4.2, 2.6, 0.2], ["tireur", 9.0, 0.4, 0.0], ["tank", 8.6, 3.4, -0.5],
	["petard", 5.4, -3.6, 0.6], ["tireur", 10.5, -3.2, 0.4], ["fissureur", 11.5, 2.8, -0.3],
]
var _suffix := "apres"
var _map := "fonderie"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	for a: String in args.slice(1):
		if a.begins_with("carte="):
			_map = a.substr(6)
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	# Le settings.cfg de la VM peut être en mode daltonien : la capture force le mode normal sans l'enregistrer
	var opts := root.get_node_or_null("Settings")
	if opts != null and opts.get("gameplay") is Dictionary:
		(opts.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	Rng.begin_match(7)
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("map", _map)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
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
	var placed: Array[Node3D] = []
	for h: Array in HORDE:
		if not ResourceLoader.exists(SCENES[h[0]]):
			continue
		var e := (load(SCENES[h[0]]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 50.0)
		arena.add_child(e)
		e.global_position = hero.global_position + fwd * float(h[1]) + side * float(h[2])
		placed.append(e)
	await _wait(3)
	for e in placed:
		e.set_physics_process(false)
	await create_timer(1.0).timeout
	for i in placed.size():
		var e := placed[i]
		var to := hero.global_position - e.global_position
		var body := e.get_node_or_null("Body") as Node3D
		if body != null:
			body.rotation.y = atan2(-to.x, -to.z) + float(HORDE[i][3])
	await _wait(6)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var center := cam.unproject_position(hero.global_position + fwd * 7.5 + Vector3.UP * 1.0)
	var w := int(img.get_width() * 0.6)
	var hh := int(w * 9.0 / 16.0)
	var r := Rect2i(int(center.x) - w / 2, int(center.y) - hh / 2, w, hh).intersection(Rect2i(Vector2i.ZERO, img.get_size()))
	var crop := img.get_region(r)
	for pair: Array in [["vue", img], ["gros-plan", crop]]:
		var file := "horde-%s-%s-%s.jpg" % [_map, pair[0], _suffix]
		print("SHOT ", file, " ", (pair[1] as Image).save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))
	quit()
