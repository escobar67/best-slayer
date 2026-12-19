extends GdUnitTestSuite
## F1 bis appliquée par Combat.apply : un coup de héros garde ses dégâts jusqu'à ×4, puis la chaîne est compressée ;
## un coup ennemi n'est pas touché.

const Combat := preload("res://src/gameplay/combat/combat.gd")


class Dummy extends RefCounted:
	var team := "enemy"
	var taken := 0
	func combat_profile() -> Dictionary:
		return {"team": team, "resist": {}, "armor": 0.0}
	func on_damage(final: int, _packet: RefCounted) -> void:
		taken += final


func _hit(base: float, opts: Dictionary) -> int:
	var d := Dummy.new()
	return Combat.hit(d, base, Vector3.ZERO, 0.0, opts)


func test_hero_hit_under_free_is_exact() -> void:
	assert_int(_hit(100.0, {"team": "hero", "damage_stat": 1.5, "is_crit": true, "crit_damage": 2.0})).is_equal(300)


func test_hero_triple_double_is_compressed() -> void:
	# ×2 dégâts, critique ×2, compétence ×2 déjà dans la base (100 × 2 = 200) : ×8 brut → ×5,714 (free 4, k 3)
	var got := _hit(200.0, {"team": "hero", "damage_stat": 2.0, "is_crit": true, "crit_damage": 2.0, "chain_extra": 2.0})
	assert_int(got).is_equal(571)


func test_enemy_hit_is_not_compressed() -> void:
	assert_int(_hit(100.0, {"team": "enemy_team", "damage_stat": 4.0})).is_equal(400)
