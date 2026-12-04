extends GdUnitTestSuite
## Texte de prise d'objet (GDD Objets & raretés R12 ; audit du 2026-11-30, priorité 2 : près de la caméra d'épaule,
## « Puissance brute » couvrait le héros et les ennemis). Le texte garde une taille constante à l'écran et suit les
## réglages de `loot_items.json > pickup_fx`.

const ItemPickupFx := preload("res://src/vfx/item_pickup_fx.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")


## Catalogue avec le texte dans le monde : en jeu, il est dans le bandeau du HUD (`text_in_world` false, point 41).
func _catalog() -> Dictionary:
	var catalog := ItemDB.data().duplicate(true)
	(catalog["pickup_fx"] as Dictionary)["text_in_world"] = true
	return catalog


func test_pickup_text_stays_out_of_the_world_with_the_game_data() -> void:
	# Arrange
	var world := Node3D.new()
	add_child(world)
	auto_free(world)
	var hero := Node3D.new()
	world.add_child(hero)
	# Act
	ItemPickupFx.play(world, hero, {"name": "Puissance brute", "rarity": "commun"}, ItemDB.data())
	# Assert
	assert_int(_texts(world).size()).is_equal(0)


## Textes de prise posés dans le monde (le nom ; sa ligne d'effet est un Label3D enfant du nom).
func _texts(world: Node) -> Array:
	return world.find_children("*", "Label3D", false, false)


func test_pickup_text_keeps_a_constant_screen_size_from_the_data() -> void:
	# Arrange
	var world := Node3D.new()
	add_child(world)
	auto_free(world)
	var hero := Node3D.new()
	world.add_child(hero)
	var catalog := _catalog()
	var cfg: Dictionary = catalog.get("pickup_fx", {})
	var item := {"name": "Puissance brute", "description": "+10 % de dégâts.", "rarity": "commun"}
	# Act
	ItemPickupFx.play(world, hero, item, catalog)
	# Assert
	var labels := _texts(world)
	assert_int(labels.size()).is_equal(1)
	var label := labels[0] as Label3D
	assert_bool(bool(cfg.get("text_fixed_size", false))).is_true()
	assert_bool(label.fixed_size).is_true()
	assert_float(label.pixel_size).is_equal_approx(float(cfg["text_pixel_size"]), 0.00001)
	assert_int(label.font_size).is_equal(int(cfg["text_font_size"]))
	assert_float(label.global_position.y).is_equal_approx(float(cfg["text_height"]), 0.001)


func test_second_pickup_text_stacks_above_the_first() -> void:
	# Arrange
	var world := Node3D.new()
	add_child(world)
	auto_free(world)
	var hero := Node3D.new()
	world.add_child(hero)
	var catalog := _catalog()
	var item := {"name": "Puissance brute", "description": "+10 % de dégâts.", "rarity": "commun"}
	# Act
	ItemPickupFx.play(world, hero, item, catalog, 0)
	ItemPickupFx.play(world, hero, item, catalog, 1)
	# Assert
	var labels := _texts(world)
	assert_int(labels.size()).is_equal(2)
	var gap := (labels[1] as Label3D).global_position.y - (labels[0] as Label3D).global_position.y
	assert_float(gap).is_equal_approx(float((catalog["pickup_fx"] as Dictionary)["text_stack"]), 0.001)


func test_pickup_text_puts_the_effect_on_a_smaller_line_beside_the_hero() -> void:
	# Arrange (audit visuel du 2026-12-03, axe 3 : nom puis effet, plus petits et sur le côté du héros)
	var world := Node3D.new()
	add_child(world)
	auto_free(world)
	var hero := Node3D.new()
	world.add_child(hero)
	var catalog := _catalog()
	var cfg: Dictionary = catalog["pickup_fx"]
	var item := {"name": "Puissance brute", "description": "+10 % de dégâts.", "rarity": "commun"}
	# Act
	ItemPickupFx.play(world, hero, item, catalog)
	# Assert
	var name_label := _texts(world)[0] as Label3D
	assert_str(name_label.text).is_equal("Puissance brute")
	var subs := name_label.find_children("*", "Label3D", false, false)
	assert_int(subs.size()).is_equal(1)
	var effect := subs[0] as Label3D
	assert_str(effect.text).is_equal("+10 % de dégâts.")
	assert_int(effect.font_size).is_equal(int(cfg["text_effect_font_size"]))
	assert_bool(effect.font_size < name_label.font_size).is_true()
	assert_bool(effect.fixed_size).is_true()
	assert_float(effect.offset.y).is_less(0.0)
	assert_float(name_label.offset.x).is_equal(float(cfg["text_offset_x"]))


func test_pickup_text_without_short_effect_shows_the_name_alone() -> void:
	# Arrange
	var world := Node3D.new()
	add_child(world)
	auto_free(world)
	var hero := Node3D.new()
	world.add_child(hero)
	var long_desc := "x".repeat(ItemPickupFx.MAX_EFFECT_TEXT_LENGTH + 1)
	var item := {"name": "Lame du Néant", "description": long_desc, "rarity": "epique"}
	# Act
	ItemPickupFx.play(world, hero, item, _catalog())
	# Assert
	var name_label := _texts(world)[0] as Label3D
	assert_int(name_label.find_children("*", "Label3D", false, false).size()).is_equal(0)
	assert_str(ItemPickupFx.effect_line(item)).is_equal("")
