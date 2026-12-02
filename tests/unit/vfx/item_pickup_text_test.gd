extends GdUnitTestSuite
## Texte de prise d'objet (GDD Objets & raretés R12 ; audit du 2026-11-30, priorité 2 : près de la caméra d'épaule,
## « Puissance brute » couvrait le héros et les ennemis). Le texte garde une taille constante à l'écran et suit les
## réglages de `loot_items.json > pickup_fx`.

const ItemPickupFx := preload("res://src/vfx/item_pickup_fx.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")


func _texts(world: Node) -> Array:
	return world.find_children("*", "Label3D", true, false)


func test_pickup_text_keeps_a_constant_screen_size_from_the_data() -> void:
	# Arrange
	var world := Node3D.new()
	add_child(world)
	auto_free(world)
	var hero := Node3D.new()
	world.add_child(hero)
	var catalog := ItemDB.data()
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
	var catalog := ItemDB.data()
	var item := {"name": "Puissance brute", "description": "+10 % de dégâts.", "rarity": "commun"}
	# Act
	ItemPickupFx.play(world, hero, item, catalog, 0)
	ItemPickupFx.play(world, hero, item, catalog, 1)
	# Assert
	var labels := _texts(world)
	assert_int(labels.size()).is_equal(2)
	var gap := (labels[1] as Label3D).global_position.y - (labels[0] as Label3D).global_position.y
	assert_float(gap).is_equal_approx(float((catalog["pickup_fx"] as Dictionary)["text_stack"]), 0.001)
