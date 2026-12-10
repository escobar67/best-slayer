extends GdUnitTestSuite
## Légendaires de comportement (audit AAA 2026-12-09, constat 8 ; GDD Objets & raretés R16) : règles pures et données.

const ItemBehaviors := preload("res://src/gameplay/items/item_behaviors.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const ItemBudget := preload("res://src/gameplay/items/item_budget.gd")


func _legendary_generics() -> Array:
	var out: Array = []
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item.get("rarity", "")) == "legendaire" and str(item.get("hero", "")) == "" and str(item.get("family", "")) != "":
			out.append(item)
	return out


## Constat 8 : aucun légendaire commun à tous les héros n'est un simple pourcentage.
func test_every_generic_family_legendary_changes_a_behavior() -> void:
	var items := _legendary_generics()
	assert_int(items.size()).is_equal(6)
	for item: Dictionary in items:
		assert_str(str(item.get("special", ""))).override_failure_message("%s sans effet" % item["id"]).is_not_empty()


func test_each_behavior_has_label_params_points_and_a_recap_tag() -> void:
	var data := ItemDB.data()
	var hud: Dictionary = preload("res://src/core/game_data.gd").load_json("res://assets/data/hud.json")
	var tags: Dictionary = hud["end_recap"]["item_tags"]
	for effect: String in ItemBehaviors.TAGS:
		assert_bool((data["special_labels"] as Dictionary).has(effect)).override_failure_message(effect).is_true()
		assert_bool((data["special_params"] as Dictionary).has(effect)).override_failure_message(effect).is_true()
		assert_float(float(data["budget"]["effect_points"].get(effect, 0.0))).is_greater(0.0)
		assert_str(str(tags.get(effect, ""))).is_equal(effect)


func test_behavior_legendaries_stay_in_the_legendary_budget() -> void:
	for item: Dictionary in _legendary_generics():
		var pts := ItemBudget.points(item, ItemDB.data()["budget"])
		assert_float(pts).override_failure_message("%s : %.2f points" % [item["id"], pts]).is_between(6.0, 10.0)


func test_wave_fires_once_every_needed_hits_and_keeps_the_rest() -> void:
	assert_array(ItemBehaviors.wave_step(0, 5, 6)).is_equal([5, 0])
	assert_array(ItemBehaviors.wave_step(5, 1, 6)).is_equal([0, 1])
	assert_array(ItemBehaviors.wave_step(4, 9, 6)).is_equal([1, 2])
	assert_array(ItemBehaviors.wave_step(3, 0, 6)).is_equal([3, 0])


func test_nova_triggers_only_when_crossing_the_threshold_with_recharge_ready() -> void:
	assert_bool(ItemBehaviors.nova_triggers(40.0, 30.0, 100.0, 0.35, 10, 0)).is_true()
	assert_bool(ItemBehaviors.nova_triggers(30.0, 20.0, 100.0, 0.35, 10, 0)).is_false()   # déjà sous le seuil
	assert_bool(ItemBehaviors.nova_triggers(40.0, 30.0, 100.0, 0.35, 10, 11)).is_false()  # recharge
	assert_bool(ItemBehaviors.nova_triggers(40.0, 0.0, 100.0, 0.35, 10, 0)).is_false()    # coup mortel


func test_thorns_damage_scales_with_hit_and_stacks() -> void:
	assert_float(ItemBehaviors.thorns_damage(20.0, 0.6, 6.0, 1)).is_equal_approx(18.0, 0.001)
	assert_float(ItemBehaviors.thorns_damage(20.0, 0.6, 6.0, 2)).is_equal_approx(36.0, 0.001)
	assert_float(ItemBehaviors.thorns_damage(-5.0, 0.6, 6.0, 1)).is_equal_approx(6.0, 0.001)


func test_effect_tags_never_feed_another_effect() -> void:
	for tag: String in ItemBehaviors.TAGS:
		assert_bool(ItemBehaviors.is_effect_tag(tag)).is_true()
	assert_bool(ItemBehaviors.is_effect_tag("combo")).is_false()
