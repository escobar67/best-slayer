extends GdUnitTestSuite
## Couvre : Fissureur (2026-12-11) — géométrie pure des zones (centre devant lui, front qui court, couloir), données de
## `enemies.json > types > fissureur` (télégraphe ≥ minimum, feu, zone longue et étroite), couleur orange du feu.

const Fissureur := preload("res://src/gameplay/enemies/fissureur.gd")


func _data() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/enemies.json"))


func test_front_runs_from_zero_to_full_length_during_rush() -> void:
	assert_float(Fissureur.fissure_reach(0.0, 0.3, 9.0)).is_equal(0.0)
	assert_float(Fissureur.fissure_reach(0.15, 0.3, 9.0)).is_equal_approx(4.5, 0.001)
	assert_float(Fissureur.fissure_reach(1.0, 0.3, 9.0)).is_equal(9.0)


func test_point_is_in_fissure_only_once_the_front_passed_it() -> void:
	var origin := Vector3.ZERO
	var dir := Vector3(0, 0, -1)
	assert_bool(Fissureur.in_fissure(Vector3(0, 0, -5), origin, dir, 4.0, 0.75)).is_false()
	assert_bool(Fissureur.in_fissure(Vector3(0, 0, -5), origin, dir, 6.0, 0.75)).is_true()
	assert_bool(Fissureur.in_fissure(Vector3(1.0, 0, -5), origin, dir, 9.0, 0.75)).is_false()   # à côté
	assert_bool(Fissureur.in_fissure(Vector3(0, 0, 1), origin, dir, 9.0, 0.75)).is_false()     # derrière
	assert_bool(Fissureur.in_fissure(Vector3(0, 0, -1), origin, dir, 0.0, 0.75)).is_false()    # pas encore ouverte


func test_data_keeps_a_readable_fire_zone() -> void:
	var all := _data()
	var d: Dictionary = all["types"]["fissureur"]
	assert_float(float(d["burrow"]) * (1.0 - float(all["prep_jitter"]))).is_greater_equal(float(all["min_telegraph"]))
	# Chaque zone s'annonce au moins min_telegraph s avant de s'ouvrir, et elles ne s'empilent pas d'un coup
	assert_float(float(d["zone_telegraph"])).is_greater_equal(float(all["min_telegraph"]))
	assert_float(float(d["zone_interval"])).is_greater(float(d["fissure_rush"]))
	assert_str(str(d["damage_type"])).is_equal("feu")
	assert_float(float(d["zone_length"])).is_greater(float(d["zone_width"]) * 2.0)
	assert_float(float(d["burn_dps"])).is_less(float(d["damage"]))
	# Il garde ses distances : sa portée d'attaque dépasse sa distance préférée
	assert_float(float(d["trigger_range"])).is_greater(float(d["max_distance"]))


func test_zone_opens_ahead_of_him_and_front_starts_at_its_back_end() -> void:
	var c := Fissureur.zone_center(Vector3(2, 1, 0), Vector3(0, 0, -2), 1.5)
	assert_vector(c).is_equal_approx(Vector3(2, 0, -1.5), Vector3.ONE * 0.001)
	assert_vector(Fissureur.zone_origin(c, Vector3(0, 0, -1), 4.0)).is_equal_approx(Vector3(2, 0, 0.5), Vector3.ONE * 0.001)


func test_telegraph_is_fire_orange() -> void:
	var fb: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))
	assert_str(str(fb["telegraph"]["colors"]["fissureur"]).to_upper()).is_equal("#FF8A1F")
