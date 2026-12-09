extends SceneTree
## Lumière des attaques des héros (fil « Corriger la lumière des attaques », 2026-12-08) depuis la caméra de jeu de
## La Fonderie : le héros au repos, puis les moments où il s'allumait lui-même (épée qui flambe, charge pleine,
## rattrapage de lame, préparation d'ultime, éclair à la main de Sévère, lumière d'éventail sur son buste).
## Pour une planche avant / après, lancer le script sur le code d'avant puis d'après.
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 30 --audio-driver Dummy -s res://tools/qa/capture_lumiere_heros.gd -- <héros> <suffixe>
## <héros> : fantassin, severe ou breche. Sortie : production/qa/evidence/lumiere-heros-2026-12-08/.

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/lumiere-heros-2026-12-08/"
var _hero := "fantassin"
var _suffix := "v1"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	if args.size() > 1:
		_suffix = args[1]
	_run.call_deferred()


func _shot(name: String) -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%s-%s.jpg" % [_hero, name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var settings := root.get_node("MatchSettings")
	settings.set("map", "fonderie")
	settings.set("hero", _hero)
	settings.set("mutators", "off")
	settings.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	await _frames(120)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	player.global_position = Vector3(2.0, 0.1, -8.0)
	await _frames(20)
	await _shot("0-repos")
	var parent := player.get_parent()
	var feet := player.global_position
	var fwd := Vector3.FORWARD
	match _hero:
		"fantassin":
			var ffx: GDScript = load("res://src/vfx/fantassin_fx.gd")
			# Coup d'épée : l'épée elle-même (sans traîne) au pic d'un finisher
			player.call("_pulse_sword", 4.8)
			await _frames(2)
			await _shot("1-epee-au-coup")
			await _frames(20)
			# Charge pleine (épée) et rattrapage de la lame (buste)
			ffx.call("charge_pulse", parent, feet + Vector3(0.35, 1.4, 0.0), 1.0, true)
			ffx.call("blade_catch", parent, feet + Vector3.UP * 1.2)
			if not player.has_method("_hero_light") or bool(player.call("_hero_light").get("body_flash_on_catch", true)):
				player.call("_flash", Color("#40F2D9"))
			await _frames(3)
			await _shot("2-charge-rattrapage")
		"severe":
			var sfx: GDScript = load("res://src/vfx/severe_fx.gd")
			# Coup de base : flammèche à la main ; Éventail chargé ; Ultime (couronne puis rupture)
			sfx.call("cast_flick", parent, feet + Vector3.UP * 1.25 + fwd * 0.3, fwd, true)
			var dirs: Array[Vector3] = [fwd.rotated(Vector3.UP, 0.35), fwd, fwd.rotated(Vector3.UP, -0.35)]
			sfx.call("fan_release", parent, feet + Vector3.UP * 1.2 + fwd * 0.3, dirs, 1.0)
			await _frames(3)
			await _shot("1-flammeche-eventail")
			await _frames(30)
			sfx.call("crown_release", parent, feet, fwd, 40.0)
			await _frames(3)
			await _shot("2-rupture-couronne")
		"breche":
			var bfx: GDScript = load("res://src/vfx/breche_fx.gd")
			bfx.call("charge_pulse", parent, feet, 1.0, true)
			await _frames(3)
			await _shot("1-charge-pleine")
			await _frames(20)
			bfx.call("citadel_windup", parent, feet, 0.6, fwd)
			if not player.has_method("_hero_light") or bool(player.call("_hero_light").get("body_flash_on_ultimate", true)):
				player.call("_flash", Color("#B363FF"))
			await _frames(8)
			await _shot("2-preparation-ultime")
	quit()
