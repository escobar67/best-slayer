extends SceneTree
## Captures « objets ressentis, transformations et Faille » (GDD Objets & raretés R12, R14 ; Événements, La Faille),
## depuis la caméra de jeu : prise d'un objet légendaire, bannière et aura d'une transformation, trois transformations,
## carte d'offre avec la progression, portail de la Faille et vague de Faille (repères violets).
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 -s res://tools/qa/capture_objets_faille.gd -- <suffixe> [héros]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_objets_faille.gd -- apres
## Le suffixe (« avant » / « apres ») termine le nom des fichiers ; sur une version sans transformations ni Faille,
## seules les captures possibles sont faites.

const OUT := "res://production/qa/evidence/"
const ARENA := "res://src/levels/arena/arena.tscn"
const DATE := "2026-11-15"
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var _suffix := "apres"
var _hero := "fantassin"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


## Attend `seconds` secondes de JEU (le rendu logiciel tourne à quelques images par seconde : une attente en temps
## réel laisserait les animations à moitié jouées).
func _wait_s(seconds: float) -> void:
	await create_timer(seconds).timeout


func _shot(name: String) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%s-%s.png" % [name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)), " ", img.get_size())


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item["id"]) == id:
			return item
	return {}


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file(ARENA)
	await _wait(12)
	var waves: Node = current_scene.get_node("WaveManager")
	waves.set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)   # invulnérable sans clignotement de blessure
	await _wait_s(0.5)
	# 1. Prise d'un objet légendaire : colonne, anneau et texte flottant (avant : simple éclair sur le modèle)
	player.call("add_item", _item("cadence_legendaire"))
	await _wait_s(0.15)
	await _shot("objets-prise-legendaire")
	await _wait_s(1.6)
	# 2. Carte d'offre : deux objets de puissance déjà pris, la carte annonce « Puissance 3/3 → TRANSFORMATION »
	player.call("add_item", _item("lame_aiguisee"))
	player.call("add_item", _item("puissance_rare"))
	await _wait_s(1.8)
	var ui: Node = current_scene.get_node("LevelUpUI")
	ui.call("_on_leveled_up", 2)
	await _wait_s(1.0)
	await _shot("objets-carte-progression")
	# Ferme l'offre sans choisir (l'objet choisi changerait la suite des captures) et relance le jeu
	ui.get("model").call("clear")
	ui.call("_close")
	paused = false
	await _wait_s(0.6)
	print("PAUSE après l'offre : ", paused)
	if not player.has_signal("transformation_gained"):
		print("Version sans transformations : fin des captures")
		quit()
		return
	# 3. Transformation : troisième objet de puissance → Bourreau (bannière rouge, éclat, aura au sol)
	if not (player.get("transformations") as Array).has("bourreau"):
		player.call("add_item", _item("puissance_super_rare"))
	await _wait_s(0.35)
	await _shot("objets-transformation-bourreau")
	await _wait_s(2.5)
	# 4. Trois transformations : anneaux empilés sous le héros
	for id in ["cadence_commun", "frenesie", "armure_commun", "armure_commun", "armure_rare"]:
		player.call("add_item", _item(id))
	await _wait_s(3.0)
	await _shot("objets-trois-transformations")
	# 5. La Faille : portail violet devant le héros pendant la pause, bandeau d'annonce
	var rift: Node = waves.get("rift")
	if rift == null:
		quit()
		return
	rift.set("cfg", (rift.get("cfg") as Dictionary).duplicate())
	(rift.get("cfg") as Dictionary)["chance"] = 1.0
	waves.set("current_wave", 2)
	waves.call("_enter", 1)   # Phase.WAVE
	waves.call("_end_wave")
	var portal := rift.call("portal") as Node3D
	if portal:
		portal.global_position = player.global_position + Vector3(1.5, 0.0, -7.0)
	await _wait_s(3.5)
	print("PAUSE avant la Faille : ", paused)
	await _shot("faille-portail")
	# 6. Vague de Faille : repères d'apparition violets et bandeau
	rift.call("request_open", player)
	await _wait_s(0.7)
	waves.call("_start_next_wave")
	waves.set_physics_process(true)
	await _wait_s(6.0)
	await _shot("faille-vague")
	quit()
