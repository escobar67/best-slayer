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


# --- Parvis des Astres (décor refait le 2026-11-15) -----------------------------------------------

## Boîtes de collision du décor en coordonnées du hub (le décor n'a ni rotation ni échelle sur ses meubles).
func _decor_boxes() -> Array[AABB]:
	var boxes: Array[AABB] = []
	for body in hub.get_node("Decor").find_children("*", "StaticBody3D", true, false):
		var shape := ((body as Node).get_child(0) as CollisionShape3D).shape as BoxShape3D
		var centre := (body as Node3D).global_position
		boxes.append(AABB(centre - shape.size * 0.5, shape.size))
	return boxes


func test_hub_decor_has_portal_galleries_and_training_corner() -> void:
	for path in ["Decor/Portail", "Decor/GalerieEst", "Decor/GalerieOuest", "Decor/GalerieSud", "Decor/Terrasse",
			"Decor/Entrainement"]:
		assert_object(hub.get_node_or_null(path)).override_failure_message("manque " + path).is_not_null()


func test_stations_show_a_light_pool_and_no_flat_ring() -> void:
	# 2026-12-10 (Juan David) : plus aucun cercle plat au sol ; la zone se lit par une lueur et une vraie lumière
	for n in hub.get_children():
		if "station_id" in n:
			assert_object(n.get_node_or_null("Cercle")).override_failure_message(str(n.station_id)).is_null()
			var glow: Node = n.get_node_or_null("Lueur")
			assert_object(glow).override_failure_message(str(n.station_id)).is_not_null()
			assert_bool(glow.get_children().any(func(c: Node) -> bool: return c is OmniLight3D)).is_true()
			for c: Node in n.find_children("*", "MeshInstance3D", true, false):
				assert_bool((c as MeshInstance3D).mesh is TorusMesh).override_failure_message(str(n.station_id)).is_false()


func test_station_centres_spawn_and_dummy_are_clear_of_decor_collisions() -> void:
	# le héros (rayon ~0,4 m) doit pouvoir se tenir au centre de chaque station, au départ et devant le mannequin
	var spots: Array[Vector3] = [Vector3(0, 1, 6), Vector3(-9, 1, -3.5)]
	for n in hub.get_children():
		if "station_id" in n:
			spots.append((n as Node3D).global_position + Vector3(0, 1, 0))
	var boxes := _decor_boxes()
	assert_int(boxes.size()).is_greater_equal(12)
	for spot in spots:
		for box in boxes:
			assert_bool(box.grow(0.4).has_point(spot)).override_failure_message("%s bloqué par %s" % [spot, box]).is_false()


func test_decor_collisions_stay_near_the_edges_of_the_play_area() -> void:
	# les meubles bordent le parvis : le centre (12 × 10 m devant la porte) reste libre pour bouger et dasher
	var centre := AABB(Vector3(-6, 0, -8), Vector3(12, 3, 16))
	for box in _decor_boxes():
		assert_bool(centre.intersects(box)).override_failure_message(str(box)).is_false()
