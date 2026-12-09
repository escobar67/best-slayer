extends GdUnitTestSuite
## Corrections restantes de l'audit des héros du 2026-12-05 (/mnt/project-files/audits/heros-2026-12-05/) : règles
## pures (nombre d'éclats de l'Éventail, pulsations de base de « Braise contenue ») et valeurs du catalogue.

const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const HeroMoves := preload("res://src/gameplay/player/hero_moves.gd")
const GameData := preload("res://src/core/game_data.gd")


func _item(id: String) -> Dictionary:
	for item: Dictionary in GameData.get_domain("loot_items")["items"]:
		if item["id"] == id:
			return item
	return {}


func test_fan_count_adds_one_shard_per_two_bonus_up_to_the_cap() -> void:
	# Arrange
	var c := {"base_projectiles": 2, "bonus_per_projectile": 2, "max_projectiles": 5}
	# Act / Assert
	assert_int(HeroMoves.fan_count(c, 0)).is_equal(2)
	assert_int(HeroMoves.fan_count(c, 1)).is_equal(2)
	assert_int(HeroMoves.fan_count(c, 3)).is_equal(3)
	assert_int(HeroMoves.fan_count(c, 6)).is_equal(5)
	assert_int(HeroMoves.fan_count(c, 10)).is_equal(5)


func test_fan_count_without_audit_keys_keeps_one_shard_per_bonus() -> void:
	assert_int(HeroMoves.fan_count({"base_projectiles": 2}, 3)).is_equal(5)
	assert_int(HeroMoves.fan_count({"base_projectiles": 2}, -1)).is_equal(2)


func test_contained_pulses_ignore_the_bellows_extra_pulses() -> void:
	assert_int(HeroKit.contained_base_pulses(5, 2)).is_equal(3)
	assert_int(HeroKit.contained_base_pulses(1, 2)).is_equal(0)
	assert_int(HeroKit.contained_base_pulses(3, 0)).is_equal(3)


func test_catalogue_values_follow_the_audit() -> void:
	# Boucle temporelle légendaire 0,7 → 0,5 ; Braise contenue épique 2 → 1,5
	assert_float(float(_item("return_skill_refund_legendaire")["stats"]["return_skill_refund"])).is_equal(0.5)
	assert_float(float(_item("seal_contained_epique")["stats"]["seal_contained_mult"])).is_equal(1.5)
