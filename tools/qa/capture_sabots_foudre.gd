extends SceneTree
## Sabots de foudre (objet PvP, dash ×2) vus depuis la caméra de jeu, 2026-12-18 : héros chargé qui court, puis départ
## du dash chargé. `avant` rejoue l'ancien rendu (Fx.nova : éclairs droits en rubans pâles = « plaques blanches ») ;
## `apres` appelle les effets du jeu (PvpItemBehaviors.hooves_charged_fx / hooves_dash_fx).
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 --audio-driver Dummy -s res://tools/qa/capture_sabots_foudre.gd -- apres
## Fichiers : production/qa/evidence/sabots-foudre-<mode>-<moment>.png

const OUT := "res://production/qa/evidence/"
const HUB := "res://src/levels/hub/hub.tscn"
const Fx := preload("res://src/core/fx.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var _player: CharacterBody3D
var _mode := "apres"
## Chargé à l'exécution : le script référence des autoloads absents à la compilation d'un script `-s`
var B: GDScript


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		_mode = a
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + "sabots-foudre-%s-%s.png" % [_mode, name])))


func _charged(at: Vector3) -> void:
	if _mode == "avant":
		Fx.nova(_player.get_parent(), at + Vector3.UP * 0.15, 0.6, B.LIGHTNING_COLOR, 4, 0.2)
	else:
		B.hooves_charged_fx(_player.get_parent(), at)


func _dash(at: Vector3, dir: Vector3) -> void:
	if _mode == "avant":
		Fx.nova(_player.get_parent(), at, 1.2, B.LIGHTNING_COLOR, 6, 0.3)
	else:
		B.hooves_dash_fx(_player.get_parent(), at, dir)


func _run() -> void:
	B = load("res://src/gameplay/items/pvp_item_behaviors.gd")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file(HUB)
	await _wait(60)
	_player = get_first_node_in_group("player") as CharacterBody3D
	var items: GDScript = load("res://src/gameplay/items/pvp_items.gd")
	if _mode != "sans":
		_player.call("add_item", items.call("card", items.call("catalog"), "sabots_foudre"))
	# vraie course : 3 s sans coup reçu chargent les sabots (le jeu pose lui-même les éclats et le dash ×2)
	for i in 200:
		_player.submit_frame(InputFrame.make(i, Vector2(0.6, -1), _player.pivot.rotation.y, 0))
		await physics_frame
	await _shot("course")
	_player.submit_frame(InputFrame.make(200, Vector2(0.6, -1), _player.pivot.rotation.y, InputFrame.DASH))
	for i in 5:
		await physics_frame
		_player.submit_frame(InputFrame.make(201 + i, Vector2(0.6, -1), _player.pivot.rotation.y, 0))
	await _shot("dash")
	for i in 8:
		await physics_frame
		_player.submit_frame(InputFrame.make(206 + i, Vector2(0.6, -1), _player.pivot.rotation.y, 0))
	await _shot("dash-fin")
	print("charged=", _player.get("_pvp_fx").get("hooves_charged"), " active=", _player.get("_pvp_fx").get("active"))
	quit()
