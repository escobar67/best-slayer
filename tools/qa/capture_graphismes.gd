extends SceneTree
## Captures avant / après du chantier graphismes (2026-11-22) depuis la caméra de jeu : groupe mixte d'ennemis avec leur
## IA, le héros enchaîne combo, finisher, compétence et dash. Lancer avec `--fixed-fps 30` : chaque image rendue avance
## le jeu de 1/30 s, donc les impacts brefs (0,1 à 0,3 s) tombent dans les captures même en rendu logiciel.
## Rendu : 0 = classique (avant), 1 = peint (après). Qualité des effets : 0 bas, 1 moyen, 2 haut.
## Linux (Forward+ logiciel, Vulkan lavapipe) :
##   xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 --fixed-fps 30 \
##     -s res://tools/qa/capture_graphismes.gd -- <suffixe> <héros> <rendu> <qualité> [carte] [date]
## carte : identifiant de arena_maps.json (« cour » par défaut, « cour_jour » = la Cour en plein jour, 2026-12-02).
## dossier (facultatif, 2026-12-04) : sous-dossier de production/qa/evidence/ ; s'il est donné, une seule vue (« 1-ambiance »)
## est prise puis l'outil s'arrête (rendu logiciel lent : une vue par arène pour les avant / après d'éclairage).
## Écrit aussi une ligne « PERF » par capture : appels de dessin, objets, primitives, temps CPU de l'image.

const OUT := "res://production/qa/evidence/"
const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 2.6, -0.9], ["faucheur", 3.0, 0.9], ["faucheur", 4.5, 0.0], ["tireur", 8.0, -3.5],
	["tank", 6.5, 2.5], ["petard", 4.0, -2.4], ["petard", 5.0, 2.8]]

var _suffix := "apres"
var _hero := "fantassin"
var _look := 1
var _quality := 2
var _map := "cour"
var _date := "2026-11-22"
var _dir := ""
var _player: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	if args.size() > 2:
		_look = int(args[2])
	if args.size() > 3:
		_quality = int(args[3])
	if args.size() > 4:
		_map = args[4]
	if args.size() > 5:
		_date = args[5]
	if args.size() > 6:
		_dir = args[6].trim_suffix("/") + "/"
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := "gfx-%s-%s-%s-%s.jpg" % [_hero, name, _suffix, _date] if _dir.is_empty() else \
		"%s-%s-%s.jpg" % [_map, name, _suffix]
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT + _dir))
	# JPEG : une série PNG pèse plus de 10 Mo (leçon du 2026-11-21)
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + _dir + file), 0.85))
	print("PERF %s draw=%d objets=%d prims=%d cpu_ms=%.2f" % [name,
		Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME),
		Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0])
	var hl := current_scene.get_node_or_null("LumiereHeros") as Light3D
	if hl != null and _player != null:
		print("LUMIERE_HEROS visible=%s energie=%.2f distance=%.2f" % [hl.visible, hl.light_energy,
			hl.global_position.distance_to(_player.global_position)])


func _spawn(arena: Node, type: String, pos: Vector3) -> Node3D:
	var e := (load(SCENES[type]) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 40.0)   # personne ne meurt : pas d'écran de niveau pendant la série
	arena.add_child(e)
	e.global_position = pos
	return e


func _press(buttons: int) -> void:
	_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), buttons))


func _run() -> void:
	var settings := root.get_node("Settings")
	# Réglages de la capture, sans les écrire dans le profil du joueur
	(settings.get("video") as Dictionary)["render_look"] = _look
	(settings.get("video") as Dictionary)["fx_quality"] = _quality
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await _frames(12)
	var arena := current_scene
	var waves: Node = arena.get_node("WaveManager")
	waves.set_physics_process(false)
	var look := arena.get_node_or_null("ArenaLook")
	if look != null and look.has_method("apply_look"):
		look.call("apply_look")
	_player = get_first_node_in_group("player") as Node3D
	_player.set("_hurt_ticks", 0)
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		_spawn(arena, str(entry[0]), _player.global_position + fwd * float(entry[1]) + right * float(entry[2]))
	await _frames(20)
	await _shot("1-ambiance")
	if not _dir.is_empty():
		quit()
		return
	# Combo : premier coup, impact pris 3 images (0,1 s) après l'appui
	_press(InputFrame.ATTACK)
	await _frames(3)
	await _shot("2-coup")
	await _frames(4)
	_press(InputFrame.ATTACK)
	await _frames(6)
	_press(InputFrame.ATTACK)
	await _frames(5)
	await _shot("3-finisher")
	await _frames(3)
	await _shot("3b-finisher-sol")
	await _frames(4)
	await _shot("3c-finisher-sol")
	await _frames(10)
	_press(InputFrame.SKILL)
	await _frames(5)
	await _shot("4-competence")
	await _frames(12)
	for k in 3:
		_press(InputFrame.ATTACK)
		await _frames(5)
	await _shot("5-melee")
	_press(InputFrame.DASH)
	await _frames(4)
	await _shot("6-dash")
	await _frames(20)
	# Coup chargé : bouton d'attaque maintenu ~1,3 s, puis relâché
	for i in 40:
		_press(InputFrame.ATTACK)
		await process_frame
		if i == 30:
			await _shot("7-charge")
	_press(0)
	await _frames(3)
	await _shot("8-charge-relache")
	await _frames(25)
	# Ultime : jauge remplie par l'outil, préparation puis déclenchement
	var gauge: Variant = _player.get("_ult")
	if gauge is Object:
		(gauge as Object).call("set_charge", 1000.0)
	_press(InputFrame.ULTIMATE)
	await _frames(4)
	await _shot("9-ultime-prepa")
	await _frames(8)
	await _shot("10-ultime")
	await _frames(8)
	await _shot("11-ultime-suite")
	quit()
