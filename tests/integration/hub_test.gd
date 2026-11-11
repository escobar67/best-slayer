extends GdUnitTestSuite
## Intégration : le hub 3D se charge, expose ses stations, le héros n'y subit aucun dégât, le mannequin encaisse sans mourir.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")

var hub: Node


func before_test() -> void:
	Rng.authority_override = -1
	hub = (load("res://src/levels/hub/hub.tscn") as PackedScene).instantiate()
	add_child(hub)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(hub):
		hub.queue_free()
	await get_tree().process_frame


func test_stations_exist() -> void:
	var ids: Array = []
	for n in hub.get_children():
		if "station_id" in n:
			ids.append(n.station_id)
	assert_array(ids).contains_exactly_in_any_order(["arena_door", "wardrobe", "records", "options", "combos"])


func test_hero_takes_no_damage_in_hub() -> void:
	var player := get_tree().get_first_node_in_group("player")
	assert_bool(player.call("is_invulnerable")).is_true()
	var before: float = player.get("health")
	var dealt: int = Combat.hit(player, 50.0, Vector3.ZERO, 0.0, {"team": "enemy"})
	assert_int(dealt).is_equal(0)
	assert_float(player.get("health")).is_equal(before)


func test_dummy_absorbs_and_reports_dps() -> void:
	var dummy := get_tree().get_first_node_in_group("training_dummy")
	assert_object(dummy).is_not_null()
	var dealt: int = Combat.hit(dummy, 40.0, Vector3.ZERO, 0.0, {"team": "hero"})
	assert_int(dealt).is_equal(40)
	assert_float(dummy.call("dps")).is_greater(0.0)
	Combat.hit(dummy, 100000.0, Vector3.ZERO, 0.0, {"team": "hero"})
	assert_bool(is_instance_valid(dummy)).is_true()


func test_workshop_records_confirmed_hero_hits_only_once() -> void:
	hub._start_combo_training()
	var dummy := get_tree().get_first_node_in_group("training_dummy")
	var hero := get_tree().get_first_node_in_group("player")
	var options := {"team": "hero", "source": hero, "tag": "dash_attack", "recall_charged": true}
	Combat.hit(dummy, 20.0, Vector3.ZERO, 0.0, options)
	Combat.hit(dummy, 20.0, Vector3.ZERO, 0.0, options)
	assert_int(hub._completed_combos.size()).is_equal(1)
	assert_bool(hub._completed_combos.has("return_dash")).is_true()
	hub._start_combo_training()
	assert_bool(hub._completed_combos.is_empty()).is_true()
