extends GdUnitTestSuite
## Couvre : orbite des croissants de Sévère (2026-11-12, inspiration lames d'Irelia) et découpe en volées.
## Logique pure de `SevereCrescents` : mêmes données et même temps ⇒ même position.

const SevereCrescents := preload("res://src/gameplay/player/severe_crescents.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")


func _orbit() -> Dictionary:
	return Roster.data("severe")["orbit"]


## Un clic = un croissant : ils partent dans l'ordre de la chaîne, à gauche puis à droite en alternance.
func test_crescents_alternate_left_and_right() -> void:
	var sides: Array = []
	for slot in 5:
		sides.append(SevereCrescents.throw_side(slot))
	assert_array(sides).is_equal([0, 1, 0, 1, 0])


func test_orbit_is_deterministic() -> void:
	var a := SevereCrescents.orbit_point(_orbit(), 4.2, 3, 8)
	var b := SevereCrescents.orbit_point(_orbit(), 4.2, 3, 8)
	assert_bool(a.is_equal_approx(b)).is_true()


func test_crescents_follow_each_other_on_the_same_path() -> void:
	# le croissant 1 passe où était le croissant 0, `gap / speed` secondes plus tôt (même motif)
	var orbit := {"speed": 2.0, "gap": 0.5, "pattern_time": 100.0, "blend_time": 0.01,
		"patterns": [{"radius": [1.0, 0.8], "height": 1.2, "wave": [0.3, 1.0], "tilt_deg": 20.0}]}
	var leader := SevereCrescents.orbit_point(orbit, 10.0, 0, 3)
	var follower_later := SevereCrescents.orbit_point(orbit, 10.25, 1, 3)
	assert_bool(leader.is_equal_approx(follower_later)).is_true()


func test_orbit_stays_around_her_body_and_never_inside_it() -> void:
	for slot in 12:
		for step in 40:
			var p := SevereCrescents.orbit_point(_orbit(), float(step) * 0.37, slot, 12)
			assert_float(Vector2(p.x, p.z).length()).is_greater(0.35)
			assert_float(p.y).is_between(0.4, 2.1)


func test_orbit_moves_between_shoulders_and_waist() -> void:
	var highest := -INF
	var lowest := INF
	for step in 400:
		var p := SevereCrescents.orbit_point(_orbit(), float(step) * 0.05, 0, 2)
		highest = maxf(highest, p.y)
		lowest = minf(lowest, p.y)
	assert_float(highest).is_greater(1.55)
	assert_float(lowest).is_less(1.0)


func test_a_full_chain_spreads_evenly_instead_of_overlapping() -> void:
	var orbit := {"speed": 2.0, "gap": 0.6, "pattern_time": 100.0, "patterns": [{"radius": [1.0, 1.0], "height": 1.0}]}
	var a := SevereCrescents.orbit_point(orbit, 0.0, 0, 20)
	var b := SevereCrescents.orbit_point(orbit, 0.0, 1, 20)
	assert_float(a.distance_to(b)).is_equal_approx(2.0 * sin(TAU / 20.0 / 2.0), 0.001)
