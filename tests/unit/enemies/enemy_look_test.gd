extends GdUnitTestSuite
## Couvre : direction artistique globale (2026-12-14, design/art/direction-artistique.md § 7 et § 10) — matière
## commune des ennemis (enemies.json > look, enemy_shapes.gd > look_options). Présentation seule.

const EnemyShapes := preload("res://src/gameplay/enemies/enemy_shapes.gd")
const GameData := preload("res://src/core/game_data.gd")
const TYPES: Array[String] = ["faucheur", "tireur", "tank", "petard", "fissureur"]


func test_look_options_type_overrides_default_key_by_key() -> void:
	# Arrange
	var look := {"enabled": true, "default": {"saturation": 0.5, "rim": 0.4}, "types": {"tank": {"saturation": 0.7}}}
	# Act
	var opts := EnemyShapes.look_options(look, "tank")
	# Assert
	assert_dict(opts).is_equal({"saturation": 0.7, "rim": 0.4})


func test_look_options_disabled_returns_nothing() -> void:
	var look := {"enabled": false, "default": {"saturation": 0.5}}
	assert_dict(EnemyShapes.look_options(look, "faucheur")).is_empty()
	assert_dict(EnemyShapes.look_options({}, "faucheur")).is_empty()


func test_data_keeps_enemy_bodies_in_the_world_palette() -> void:
	# Règle § 10.3 : le corps d'un ennemi est ramené vers la palette du monde (saturation de texture < 1) ;
	# la teinte commune n'est jamais une couleur réservée (teinte froide, quasi neutre).
	var look: Dictionary = GameData.get_domain("enemies").get("look", {})
	assert_bool(bool(look.get("enabled", false))).is_true()
	for id in TYPES:
		var opts := EnemyShapes.look_options(look, id)
		assert_float(float(opts.get("saturation", 1.0))).is_less(1.0)
		var tint := Color.html(str(opts.get("tint", "#FFFFFF")))
		assert_float(tint.s).is_less(0.15)
