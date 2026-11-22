extends GdUnitTestSuite
## Provocation de la garde de Brèche (GDD Multijoueur PVE S1, recommandation 13) : pendant sa garde, un héros à moins
## de `guard_radius` m d'un ennemi a un bonus de menace de `guard_threat_bonus` (12) au lieu de 6, même sans frapper.

const TargetSelector := preload("res://src/gameplay/enemies/target_selector.gd")
const GameData := preload("res://src/core/game_data.gd")

const A := 1   # Brèche
const B := 2   # allié qui frappe


func _selector() -> RefCounted:
	var s := TargetSelector.new()
	s.configure(GameData.load_json("res://assets/data/enemies.json")["ai"]["targeting"])
	return s


func _cands(da: float, guarding: bool, db: float) -> Array:
	return [{"key": A, "slot": 1, "distance": da, "targetable": true, "guarding": guarding},
			{"key": B, "slot": 2, "distance": db, "targetable": true}]


## B frappe à 3 m (3 − 6 = −3) ; Brèche en garde à 5 m (5 − 12 = −7) attire l'ennemi.
func test_guarding_breche_draws_the_enemy_from_a_hitting_ally() -> void:
	# Arrange
	var s := _selector()
	s.record_hit(B, 9.5)
	# Act
	var picked: int = s.pick(_cands(5.0, true, 3.0), 10.0)
	# Assert
	assert_int(picked).is_equal(A)


## Sans garde, l'allié qui frappe reste la cible (règle F1 du GDD IA inchangée).
func test_without_guard_the_hitting_ally_stays_the_target() -> void:
	var s := _selector()
	s.record_hit(B, 9.5)
	assert_int(s.pick(_cands(5.0, false, 3.0), 10.0)).is_equal(B)


## Au-delà du rayon de provocation (8 m), la garde ne compte pas.
func test_guard_beyond_radius_does_not_taunt() -> void:
	var s := _selector()
	s.record_hit(B, 9.5)
	assert_int(s.pick(_cands(9.0, true, 3.0), 10.0)).is_equal(B)


func test_shipped_taunt_values() -> void:
	var t: Dictionary = GameData.load_json("res://assets/data/enemies.json")["ai"]["targeting"]
	assert_float(float(t.get("guard_threat_bonus", 0.0))).is_equal(12.0)
	assert_float(float(t.get("guard_radius", 0.0))).is_equal(8.0)
