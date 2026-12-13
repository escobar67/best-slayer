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


# --- Lot 2 : épiques de famille (constat 8) ------------------------------------------------------------------------

func _epic_generics() -> Array:
	var out: Array = []
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item.get("rarity", "")) == "epique" and str(item.get("hero", "")) == "" and str(item.get("family", "")) != "" \
				and str(item.get("id", "")).ends_with("_epique"):
			out.append(item)
	return out


## Les 6 épiques de famille changent un comportement, chacun avec un effet différent de celui du légendaire de sa famille.
func test_every_generic_family_epic_changes_a_behavior_of_its_own() -> void:
	var items := _epic_generics()
	assert_int(items.size()).is_equal(6)
	var legendary_effects: Array = []
	for item: Dictionary in _legendary_generics():
		legendary_effects.append(str(item["special"]))
	var seen: Array = []
	for item: Dictionary in items:
		var effect := str(item.get("special", ""))
		assert_str(effect).override_failure_message("%s sans effet" % item["id"]).is_not_empty()
		assert_bool(ItemBehaviors.TAGS.has(effect)).override_failure_message(effect).is_true()
		assert_bool(legendary_effects.has(effect) or seen.has(effect)).is_false()
		seen.append(effect)


func test_behavior_epics_stay_in_the_epic_budget() -> void:
	var budget: Dictionary = ItemDB.data()["budget"]
	for item: Dictionary in _epic_generics():
		assert_bool(ItemBudget.within_budget(item, budget)) \
				.override_failure_message("%s : %.2f points" % [item["id"], ItemBudget.points(item, budget)]).is_true()


func test_nearest_orders_by_distance_within_range_without_randomness() -> void:
	var pts: Array = [Vector3(5, 0, 0), Vector3(1, 0, 0), Vector3(9, 0, 0), Vector3(-1, 0, 0)]
	assert_array(ItemBehaviors.nearest(Vector3.ZERO, pts, 2, 6.0)).is_equal([1, 3])   # égalité : ordre d'origine
	assert_array(ItemBehaviors.nearest(Vector3.ZERO, pts, 5, 6.0)).is_equal([1, 3, 0])
	assert_array(ItemBehaviors.nearest(Vector3.ZERO, pts, 0, 6.0)).is_equal([])


# --- Lot 3 : super rares de famille (constat 8) --------------------------------------------------------------------

func _super_rare_generics() -> Array:
	var out: Array = []
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item.get("rarity", "")) == "super_rare" and str(item.get("hero", "")) == "" \
				and str(item.get("id", "")).ends_with("_super_rare") and str(item.get("family", "")) == str(item.get("id", "")).trim_suffix("_super_rare"):
			out.append(item)
	return out


## « À partir de super rare, chaque objet change un comportement » : les 6 super rares de famille ont un effet à eux,
## différent de celui de l'épique et du légendaire de leur famille.
func test_every_generic_family_super_rare_changes_a_behavior_of_its_own() -> void:
	# Arrange
	var items := _super_rare_generics()
	var taken: Array = []
	for item: Dictionary in _legendary_generics() + _epic_generics():
		taken.append(str(item["special"]))
	# Act / Assert
	assert_int(items.size()).is_equal(6)
	var seen: Array = []
	for item: Dictionary in items:
		var effect := str(item.get("special", ""))
		assert_str(effect).override_failure_message("%s sans effet" % item["id"]).is_not_empty()
		assert_bool(ItemBehaviors.TAGS.has(effect)).override_failure_message(effect).is_true()
		assert_bool(taken.has(effect) or seen.has(effect)).override_failure_message(effect).is_false()
		seen.append(effect)


func test_behavior_super_rares_stay_in_the_super_rare_budget() -> void:
	var budget: Dictionary = ItemDB.data()["budget"]
	for item: Dictionary in _super_rare_generics():
		assert_bool(ItemBudget.within_budget(item, budget)) \
				.override_failure_message("%s : %.2f points" % [item["id"], ItemBudget.points(item, budget)]).is_true()


func test_ward_absorbs_up_to_its_points_while_active() -> void:
	assert_array(ItemBehaviors.ward_absorb(30.0, 20.0, 10, 100)).is_equal([10.0, 0.0])
	assert_array(ItemBehaviors.ward_absorb(12.0, 20.0, 10, 100)).is_equal([0.0, 8.0])
	assert_array(ItemBehaviors.ward_absorb(30.0, 20.0, 100, 100)).is_equal([30.0, 0.0])   # expiré
	assert_array(ItemBehaviors.ward_absorb(30.0, 0.0, 10, 100)).is_equal([30.0, 0.0])


func test_fan_spreads_blades_symmetrically_around_the_aim() -> void:
	var dirs := ItemBehaviors.fan_dirs(Vector3.FORWARD, 3, 30.0)
	assert_int(dirs.size()).is_equal(3)
	assert_vector(dirs[1]).is_equal_approx(Vector3.FORWARD, Vector3.ONE * 0.001)
	assert_float(rad_to_deg(dirs[0].angle_to(Vector3.FORWARD))).is_equal_approx(30.0, 0.01)
	assert_float(rad_to_deg(dirs[2].angle_to(Vector3.FORWARD))).is_equal_approx(30.0, 0.01)
	assert_float(dirs[0].x).is_equal_approx(-dirs[2].x, 0.001)
	assert_int(ItemBehaviors.fan_dirs(Vector3.FORWARD, 0, 30.0).size()).is_equal(0)
