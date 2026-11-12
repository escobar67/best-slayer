extends SceneTree
## Tous les écrans de partie à une taille d'interface donnée (2026-11-12) : tout doit tenir dans l'écran.
##   forge-<héros>, offre, pause, options, marchand, fin, lancement, porte
## xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_ecrans.gd -- <taille, ex. 1.25>
## Fichiers : production/qa/evidence/ecrans-<sujet>-<taille>-<date>.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-12"

var _scale := 1.25
var _player: Node


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_scale = float(args[0])
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", label, " ", img.save_png(ProjectSettings.globalize_path(OUT + "ecrans-%s-%s-%s.png" % [label, str(_scale), DATE])))


func _arena(hero: String) -> void:
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	root.get_node("Settings").call("set_gameplay", "ui_scale", _scale)
	_player = get_first_node_in_group("player")
	_player.set("_hurt_left", 9999.0)


var _started := false


func _run() -> void:
	if _started:
		return
	_started = true
	for hero in ["fantassin", "breche", "severe", "demain_9"]:
		await _arena(hero)
		var wm: Node = current_scene.get_node("WaveManager")
		wm.call("_enter", wm.Phase.BREAK)
		var server: Node = current_scene.get_node("MatchServer")
		var tracks: Array = server.call("forge_offer")["tracks"]
		var bought := {str(tracks[0]["id"]): int(tracks[0].get("max", 3)), str(tracks[1]["id"]): 1}
		server.call("restore", {"forge": {"gold": 999, "ferrite": 40, "bones": 3, "tracks": bought, "mutations": ["tranchant"]}})
		if hero == "breche":   # stats au plafond : la Résonance est refusée « sans effet »
			_player.call("add_item", {"id": "capture_plafond", "stats": {"skill_cooldown_mult": -5.0}})
		var shop: Node = current_scene.get_node("HUD/ForgeShop")
		shop.call("open")
		await _wait(15)
		await _shot("forge-" + hero)
		shop.call("_close")
	await _arena("breche")
	current_scene.get_node("LevelUpUI").call("_on_leveled_up", 2)
	await _wait(25)
	await _shot("offre")
	current_scene.get_node("LevelUpUI").call("_close") if current_scene.get_node("LevelUpUI").has_method("_close") else null
	paused = false
	await _arena("fantassin")
	var pause: Node = current_scene.get_node("HUD/PauseMenu")
	pause.call("open")
	await _wait(10)
	await _shot("pause")
	pause.call("_show", pause.get("_options"))
	await _wait(10)
	await _shot("options")
	pause.call("close")
	paused = false
	var events: Node = current_scene.get_node("WaveManager").get("events")
	events.call("start_event", "marchand_louche")
	await _wait(5)
	var merchant: Node = current_scene.get_node("HUD/MerchantShop")
	merchant.call("open")
	await _wait(15)
	await _shot("marchand")
	merchant.call("_close")
	await _arena("severe")
	current_scene.get_node("HUD").call("_on_victory", 754.0, 312)
	await _wait(40)
	await _shot("fin")
	quit()
