extends SceneTree
## Captures de la revue des augments (2026-11-13) : offre d'amélioration de chaque héros avec ses nouvelles cartes,
## et le Second souffle (Cape du Dernier Souffle) déclenché en arène, depuis la caméra de jeu.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_augments_revue.gd
## Fichiers : production/qa/evidence/augments-revue-<sujet>-2026-11-13.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-13"
const ARENA := "res://src/levels/arena/arena.tscn"
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const OFFERS := {
	"fantassin": ["recall_rust_marks_rare", "recall_rust_marks_epique", "storm_rust_legendaire"],
	"breche": ["perfect_guard_rare", "perfect_guard_epique", "citadel_charged_legendaire"],
	"severe": ["seal_contained_rare", "braise_pulses_add_epique", "air_detonate_rare"],
	"demain_9": ["outbound_mark_epique", "return_skill_refund_legendaire", "echo_marks_legendaire"],
}

var _player: CharacterBody3D


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + "augments-revue-%s-%s.png" % [name, DATE])))


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if item["id"] == id:
			return item
	return {}


func _open(hero: String) -> void:
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file(ARENA)
	await _wait(60)
	_player = get_first_node_in_group("player") as CharacterBody3D
	_player.set("_hurt_left", 9999.0)


func _run() -> void:
	for hero: String in OFFERS:
		await _cards(hero, OFFERS[hero])
	await _cards("fantassin", ["cape_dernier_souffle", "sablier_fele", "dague_phase"], "generiques")
	await _second_wind()
	quit()


func _cards(hero: String, ids: Array, label := "") -> void:
	await _open(hero)
	var ui: Node = current_scene.get_node("LevelUpUI")
	_player.emit_signal("leveled_up", 2)
	var model: RefCounted = ui.get("model")
	var items: Array = []
	for id: String in ids:
		items.append(_item(id))
	model.call("set_items", int(model.get("current")["id"]), items)
	ui.call("_show_cards")
	ui.set("_opened_ms", -100000)
	await _wait(30)
	await _shot("cartes-" + (label if label != "" else hero))


## Second souffle : coup mortel au milieu d'une vague, onde dorée qui repousse les ennemis proches.
func _second_wind() -> void:
	await _open("fantassin")
	await _wait(240)
	_player.call("add_item", _item("cape_dernier_souffle"))
	_player.set("_hurt_ticks", 0)
	Combat.hit(_player, 9999.0, _player.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	await _wait(6)
	await _shot("second-souffle")
