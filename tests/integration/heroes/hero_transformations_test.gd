extends GdUnitTestSuite
## Transformations sur un vrai héros (GDD Objets & raretés R12, R14, R15 ; CA-10, CA-11, CA-14).

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var _root: Node3D
var _previous_hero: String


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _hero(id: String) -> CharacterBody3D:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero(id)
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	await get_tree().physics_frame
	return hero


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item["id"]) == id:
			return item
	return {}


func test_three_power_items_make_the_executioner_once() -> void:
	var hero := await _hero("fantassin")
	var gained: Array = []
	hero.transformation_gained.connect(func(t: Dictionary) -> void: gained.append(str(t["id"])))
	hero.add_item(_item("lame_aiguisee"))
	hero.add_item(_item("puissance_rare"))
	assert_array(gained).is_empty()
	assert_int(hero.special_count("finisher_blast")).is_equal(0)
	hero.add_item(_item("puissance_super_rare"))
	hero.add_item(_item("lame_aiguisee"))
	assert_array(gained).is_equal(["bourreau"])
	assert_array(hero.transformations).is_equal(["bourreau"])
	assert_int(hero.special_count("finisher_blast")).is_equal(1)
	var aura := hero.get_node_or_null("AuraTransformations")
	assert_object(aura).is_not_null()
	assert_int(int(aura.call("count"))).is_equal(1)


func test_transformation_stats_use_their_own_source() -> void:
	var hero := await _hero("breche")
	var armor_before: float = hero.stat("armor")
	for id in ["armure_commun", "armure_commun", "armure_rare"]:
		hero.add_item(_item(id))
	var expected := armor_before + 15.0 + 15.0 + 27.0 + 10.0   # trois objets d'armure, puis Bastion (+10)
	assert_float(hero.stat("armor")).is_equal_approx(expected, 0.01)
	assert_int(hero.special_count("bulwark_pulse")).is_equal(1)


func test_severe_awakening_needs_three_of_her_kit_items() -> void:
	var hero := await _hero("severe")
	hero.add_item(_item("ember_count_add_rare"))
	hero.add_item(_item("shard_count_add_rare"))
	assert_array(hero.transformations).is_empty()
	hero.add_item(_item("air_detonate_rare"))
	assert_array(hero.transformations).is_equal(["reine_des_braises"])


func test_resume_replays_transformations_without_duplicates() -> void:
	var hero := await _hero("fantassin")
	for id in ["lame_aiguisee", "puissance_rare", "puissance_super_rare"]:
		hero.add_item(_item(id))
	var saved: Dictionary = hero.save_state()
	var again := await _hero("fantassin")
	again.load_state(saved)
	assert_array(again.transformations).is_equal(["bourreau"])
	assert_int(again.special_count("finisher_blast")).is_equal(1)
	assert_bool(again._replaying_items).is_false()


func test_bulwark_pulse_hits_nearby_enemies_with_a_cooldown() -> void:
	var hero := await _hero("breche")
	for id in ["armure_commun", "armure_commun", "armure_rare"]:
		hero.add_item(_item(id))
	var dummy := get_tree().get_first_node_in_group("training_dummy") as Node3D
	dummy.global_position = hero.global_position + Vector3.FORWARD * 1.5
	await get_tree().physics_frame
	await get_tree().physics_frame
	var ready_before: int = hero._bulwark_ready_tick
	hero._try_bulwark_pulse()
	assert_int(hero._bulwark_ready_tick).is_greater(ready_before)
	var locked: int = hero._bulwark_ready_tick
	hero._try_bulwark_pulse()   # encore en recharge : rien ne change
	assert_int(hero._bulwark_ready_tick).is_equal(locked)
