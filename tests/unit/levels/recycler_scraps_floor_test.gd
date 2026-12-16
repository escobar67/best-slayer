extends GdUnitTestSuite
## Débris au sol du Grand Recycleur : le nombre tiré entre count_min et count_max est tenu même quand un secteur
## n'a aucune place libre (décor, épaves). Régression : un secteur raté faisait tomber le compte sous count_min
## (échec intermittent de recycleur_morceaux_test selon la graine).

const RecyclerScraps := preload("res://src/levels/recycler_scraps.gd")

const CFG := {
	"floor": {
		"count_min": 7,
		"count_max": 8,
		"models": ["scrap_claw"],
		"radius": [13.0, 22.0],
		"spacing_m": 4.0,
		"footprint_m": 1.0,
		"attempts_per_sector": 20,
		"scale": [0.4, 0.5],
	}
}


func _blocked_quarter(pos: Vector2, _size: Vector3, _yaw: float) -> bool:
	# Un quart de l'anneau est occupé : les secteurs qui y tombent n'ont aucune place.
	return not (pos.x > 0.0 and pos.y > 0.0)


func test_floor_count_stays_within_bounds_when_a_sector_is_blocked() -> void:
	# Arrange
	var is_free := Callable(self, "_blocked_quarter")
	# Act + Assert : sur plusieurs graines, jamais moins que count_min ni plus que count_max
	for seed_value in 40:
		var out := RecyclerScraps.plan_floor(seed_value * 7919 + 1, CFG, is_free)
		assert_int(out.size()).is_between(7, 8)


func test_floor_bits_keep_their_spacing_after_the_fallback() -> void:
	# Arrange
	var is_free := Callable(self, "_blocked_quarter")
	# Act
	var out := RecyclerScraps.plan_floor(12345, CFG, is_free)
	# Assert
	for i in out.size():
		for j in range(i + 1, out.size()):
			assert_float((out[i]["pos"] as Vector2).distance_to(out[j]["pos"])).is_greater_equal(4.0)
