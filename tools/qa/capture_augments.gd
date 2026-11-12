extends SceneTree
## Captures des augments par kit (2026-11-12), depuis la caméra de jeu.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 --audio-driver Dummy -s res://tools/qa/capture_augments.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . --resolution 1280x720 -s res://tools/qa/capture_augments.gd
## Fichiers : production/qa/evidence/augment-<sujet>-<date>.png
##   severe-flammeches : flammèches du Sceau de braise en vol (hub, mannequin)
##   severe-tessons    : tessons projetés à la séparation des croissants
##   breche-cartes     : offre de Brèche avec ses augments d'armure et la ligne « dégâts gagnés grâce à l'armure »

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-12"
const HUB := "res://src/levels/hub/hub.tscn"
const ARENA := "res://src/levels/arena/arena.tscn"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var _player: CharacterBody3D


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _ticks(count: int, buttons := 0) -> void:
	for i in count:
		_player.submit_frame(InputFrame.make(0, Vector2.ZERO, _player.pivot.rotation.y, buttons if i == 0 else 0))
		await physics_frame


func _shot(name: String) -> void:
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + "augment-%s-%s.png" % [name, DATE])))


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if item["id"] == id:
			return item
	return {}


func _open(scene: String, hero: String) -> void:
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file(scene)
	await _wait(40)
	_player = get_first_node_in_group("player") as CharacterBody3D


func _run() -> void:
	await _severe()
	await _breche_cards()
	quit()


func _severe() -> void:
	await _open(HUB, "severe")
	var dummy := get_first_node_in_group("training_dummy") as Node3D
	var forward: Vector3 = -_player.body.global_basis.z
	dummy.global_position = _player.global_position + forward * 4.7 + forward.cross(Vector3.UP) * 3.5
	for id in ["ember_count_add_epique", "shard_count_add_epique"]:
		_player.call("add_item", _item(id))
	await _ticks(40)
	await _ticks(1, InputFrame.SKILL)
	# première pulsation : les flammèches quittent le sceau vers le mannequin, posé hors de la zone
	await _ticks(5)
	await _shot("severe-flammeches")
	await _ticks(120)
	dummy.global_position = _player.global_position + forward * 7.5
	await _ticks(10)
	await _ticks(17, InputFrame.ATTACK)
	await _ticks(17, InputFrame.ATTACK)
	# mannequin écarté : les tessons parcourent toute leur portée et restent visibles de part et d'autre de Sévère
	dummy.global_position = _player.global_position - forward * 6.0
	await _ticks(1, InputFrame.ATTACK)
	var kit: RefCounted = _player.get("_roster_kit")
	for i in 60:
		await _ticks(1)
		if int(kit.get("bolts").call("count")) > 0:
			break
	await _ticks(6)
	await _shot("severe-tessons")
	await _ticks(60)


func _breche_cards() -> void:
	await _open(ARENA, "breche")
	_player.set("_hurt_left", 9999.0)
	await _wait(60)
	_player.call("add_item", _item("armure_rare"))
	var ui: Node = current_scene.get_node("LevelUpUI")
	_player.emit_signal("leveled_up", 2)
	var model: RefCounted = ui.get("model")
	model.call("set_items", int(model.get("current")["id"]),
		[_item("armor_power_mult_rare"), _item("armure_super_rare"), _item("guard_armor_add_rare")])
	ui.call("_show_cards")
	ui.set("_opened_ms", -100000)
	await _wait(30)
	await _shot("breche-cartes")
