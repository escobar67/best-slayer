extends SceneTree
## Couvert contre les zones d'effet (GDD Combat & dégâts, cas limite « Zone d'effet à travers un mur ») dans la vraie
## arène, depuis la caméra de jeu : un Pétard explose de l'autre côté d'un socle de la Cour.
## 1) héros accroupi derrière le socle : aucun dégât ; 2) même distance, à découvert au bout du socle : il prend le coup.
## Imprime « PV avant / après » pour chaque cas (preuve) et enregistre deux captures par cas (avant, explosion).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --fixed-fps 30 -s res://tools/qa/capture_couvert.gd -- [héros]
## Sortie : production/qa/evidence/couvert-2026-12-03/<héros>-<n°>-<moment>.jpg

const OUT := "res://production/qa/evidence/couvert-2026-12-03/"
const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const PETARD_PATH := "res://src/gameplay/enemies/petard.tscn"

var _hero := "fantassin"
var _player: Node3D
var _n := 0
var _results: Array[String] = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%02d-%s" % [_hero, _n, name]
	img.save_jpg(ProjectSettings.globalize_path(OUT + file + ".jpg"), 0.9)
	print("SHOT ", file)


## Place le héros en `at`, tourné (et caméra) vers `look`.
func _place(at: Vector3, look: Vector3) -> void:
	_player.global_position = at + Vector3(0.0, 0.1, 0.0)
	_player.set("velocity", Vector3.ZERO)
	var d := look - at
	var yaw := atan2(-d.x, -d.z)
	(_player.get("pivot") as Node3D).rotation.y = yaw
	var rig := _player.get_node_or_null("CameraRig") as Node3D
	if rig != null:
		rig.rotation.y = yaw


func _case(label: String, hero_at: Vector3, blast_at: Vector3) -> void:
	_place(hero_at, blast_at)
	_player.set("health", float(_player.get("max_health")) if _player.get("max_health") != null else 100.0)
	await _frames(20)
	var petard := (load(PETARD_PATH) as PackedScene).instantiate() as Node3D
	current_scene.add_child(petard)
	petard.global_position = blast_at + Vector3(0.0, 0.1, 0.0)
	await _frames(8)
	await _shot(label + "-avant")
	var before := float(_player.get("health"))
	petard.call("_explode", petard.global_position, false)
	await _frames(3)
	await _shot(label + "-explosion")
	var after := float(_player.get("health"))
	var line := "%s : PV %.0f -> %.0f (%s)" % [label, before, after, "protégé" if after >= before else "touché"]
	print("RESULT ", line)
	_results.append(line)
	if is_instance_valid(petard):
		petard.queue_free()
	await _frames(40)   # fin de l'invulnérabilité de récupération avant le cas suivant


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var settings := root.get_node("MatchSettings")
	settings.set("mutators", "off")
	settings.set("hero", _hero)
	settings.set("map", "cour")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "cour"))
	await _frames(12)
	var arena := current_scene
	var wm := arena.get_node("WaveManager")
	wm.set("current_wave", 3)
	wm.call("_enter", 2)   # pause après la vague 3 : pas d'ennemis qui gênent
	_player = get_first_node_in_group("player") as Node3D
	(_player.get("camera") as Camera3D).make_current()
	var plinths: Array = arena.get_node("Terrain").call("features_of", "plinth")
	var f: Dictionary = plinths[0]
	var p: Vector2 = f["pos"]
	var size: Vector3 = f["size"]
	var basis := Basis(Vector3.UP, float(f["rot"]))
	var center := Vector3(p.x, 0.0, p.y)
	var normal := basis.z          # face large du socle
	var along := basis.x
	var half_depth := size.z * 0.5
	var blast := center - normal * (half_depth + 1.0)
	# 1) Derrière le socle, collé à sa face, l'explosion de l'autre côté (≈ 3 m, rayon du Pétard 3 m)
	await _case("derriere-le-socle", center + normal * (half_depth + 0.55), blast)
	# 2) À découvert : même distance de l'explosion, mais au bout du socle
	var open_blast := center + along * (size.x * 0.5 + 1.6) - normal * (half_depth + 1.0)
	await _case("a-decouvert", open_blast + normal * (size.z + 1.55), open_blast)
	for line in _results:
		print("BILAN ", line)
	print("FIN")
	quit()
