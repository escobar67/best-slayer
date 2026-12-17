extends SceneTree
## Captures du lot 6 du plan PvP, en français, 1600×900. Une vue par processus (une seule arène chargée par
## lancement : sous rendu logiciel, une deuxième arène dans le même processus n'aboutissait pas dans le temps imparti,
## alors que la même suite passe sans écran ; `tests/integration/pvp/pvp_menus_flow_test.gd` prouve « Rejouer »).
## Vues (argument après `--`) : `menus` (accueil avec l'entrée « Débordement (2v2) », puis salon), `fin-victoire`
## (Foreuse adverse détruite), `fin-defaite` (temps écoulé), `fin-egalite` (mort subite, deux Foreuses tombées),
## `fin-abandon`.
## Linux : VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json BEST_SLAYER_LANG=fr xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_pvp_menus.gd -- fin-defaite
## Un `.godot` copié de `main` sans l'import de la Foreuse : ajouter `BS_FORCE_IMPORT=1` une fois.
## Fichiers : production/qa/evidence/pvp-menus/pvp-{accueil,salon,fin-victoire,fin-defaite,fin-egalite,fin-abandon}-1600x900.png
## Les chiffres du bilan sont des exemples posés par ce script (aucun combat joué) ; les PV des Foreuses sont posés
## pour correspondre à la fin montrée.

const OUT := "res://production/qa/evidence/pvp-menus/pvp-%s-1600x900.png"
const MENU := "res://src/ui/main_menu.tscn"
const ARENA := "res://src/levels/pvp/debordement_arena.tscn"
const LobbyModel := preload("res://src/ui/pvp_lobby_model.gd")
## Graine du salon : mêmes bots « aléatoires » à chaque capture.
const SEED := 20261216
## Choix du salon capturé : le joueur en Fantassin, un adversaire choisi, deux bots « aléatoires ».
const CHOICES := {1: "fantassin", 2: "breche", 3: "random", 4: "random"}
## Fins : équipe gagnante, raison, mort subite, PV restants des Foreuses rouge et bleue (0 à 1).
const ENDS := {
	"fin-victoire": {"winner": "rouge", "reason": "foreuse", "sudden": false, "rouge": 0.62, "bleu": 0.0},
	"fin-defaite": {"winner": "bleu", "reason": "timeout", "sudden": false, "rouge": 0.41, "bleu": 0.58},
	"fin-egalite": {"winner": "", "reason": "foreuse", "sudden": true, "rouge": 0.0, "bleu": 0.0},
	"fin-abandon": {"winner": "bleu", "reason": "abandoned", "sudden": false, "rouge": 0.83, "bleu": 0.77},
}
## Bilan d'exemple par emplacement : dégâts aux héros, héros mis à terre, K.O. subis, dégâts à la Foreuse.
const SAMPLE := {1: [412, 3, 1, 9], 2: [365, 2, 2, 4], 3: [228, 1, 2, 6], 4: [190, 1, 3, 0]}
const ROSTER_IDS := ["fantassin", "breche", "severe", "demain_9"]


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	TranslationServer.set_locale("fr")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT.get_base_dir()))
	var args := OS.get_cmdline_user_args()
	var view := str(args[0]) if not args.is_empty() else "menus"
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("pvp_roster", [])
	settings.set("pvp_choices", {})
	if view == "menus":
		await _menus()
	elif ENDS.has(view):
		await _end(view, ENDS[view], settings)
	else:
		print("Vue inconnue : ", view)
	settings.set("pvp_roster", [])
	quit()


func _menus() -> void:
	change_scene_to_file(MENU)
	await _frames(60)
	var menu := current_scene
	(menu.find_child("PvpButton", true, false) as Control).grab_focus()
	await _frames(30)
	await _shot("accueil")
	menu.call("_open_pvp_lobby", false)
	var lobby: Control = menu.get("_pvp_lobby")
	lobby.set("roll_seed", SEED)
	lobby.set("choices", CHOICES.duplicate())
	lobby.call("_refresh")
	await _frames(30)
	await _shot("salon")


func _end(view: String, end: Dictionary, settings: Node) -> void:
	settings.set("pvp_roster", LobbyModel.resolve(CHOICES, SEED, ROSTER_IDS))
	change_scene_to_file(ARENA)
	await _frames(60)
	var director := current_scene.get_node("DebordementDirector")
	var stats: RefCounted = director.get("stats")
	for slot: int in SAMPLE:
		stats.call("add_hero_damage", slot, int(SAMPLE[slot][0]))
		for i in int(SAMPLE[slot][1]):
			stats.call("add_ko", slot, 0)
		for i in int(SAMPLE[slot][2]):
			stats.call("add_ko", 0, slot)
		stats.call("add_foreuse_damage", slot, float(SAMPLE[slot][3]))
	for i in 5:
		stats.call("add_send", "rouge", 14)
	for i in 7:
		stats.call("add_send", "bleu", 11)
	stats.call("add_boss", "rouge")
	for team: String in ["rouge", "bleu"]:
		var f: Node = director.call("foreuse", team)
		f.set("health", float(f.get("max_health")) * float(end[team]))
	director.set("sudden", bool(end["sudden"]))
	director.call("_finish", str(end["winner"]), str(end["reason"]))
	await _frames(4)
	var screen: Control = current_scene.get_node("HUD").get("end_screen")
	screen.set("start_delay", 0.0)
	screen.set("lock", 0.0)
	screen.set("lock_max", 0.0)
	# L'entrée suit l'horloge réelle : attendre qu'elle soit finie et le verrou levé, puis laisser l'image se poser
	while float(screen.call("age")) < 1.5:
		await process_frame
	await _frames(3)
	await _shot(view)


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT pvp-", name, " ", img.save_png(ProjectSettings.globalize_path(OUT % name)))
