extends GdUnitTestSuite
## Boss adaptatifs — logique pure (GDD Boss adaptatifs n° 13 : F1 à F4, R6, CA-01, CA-02, CA-03).

const BossAdaptive := preload("res://src/gameplay/bosses/boss_adaptive.gd")

## Réglages du GDD (valeurs de départ), indépendants des données du jeu.
const CFG := {"min_observations": 12, "threshold": 0.55, "force_max": 1.0, "second_force": 0.6, "max_habits": 2,
	"decay_period": 180.0, "decay_factor": 0.5, "dead_zone": 0.3}
const LEFT := Vector2(-1.0, 0.0)
const RIGHT := Vector2(1.0, 0.0)
const BACK := Vector2(0.0, 1.0)
const FORWARD := Vector2(0.0, -1.0)


func _dodges(model: RefCounted, slot: int, move: Vector2, n: int) -> void:
	for i in n:
		model.call("record_dodge", slot, move)


func test_classify_reads_the_held_direction_from_the_camera() -> void:
	# Act / Assert
	assert_str(BossAdaptive.classify(LEFT)).is_equal("dodge_left")
	assert_str(BossAdaptive.classify(RIGHT)).is_equal("dodge_right")
	assert_str(BossAdaptive.classify(BACK)).is_equal("dodge_back")
	assert_str(BossAdaptive.classify(FORWARD)).is_equal("dodge_forward")
	assert_str(BossAdaptive.classify(Vector2(-0.8, 0.5))).is_equal("dodge_left")


func test_dash_without_held_direction_is_not_counted() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	# Act
	var habit := str(model.record_dodge(1, Vector2(0.1, 0.0)))
	# Assert
	assert_str(habit).is_empty()
	assert_float(model.total(1)).is_equal(0.0)


## CA-01 : 15 esquives dont 11 à gauche → contre ×(1 + force), force = (11/15 − 0,55) / 0,45 ≈ 0,407.
func test_fifteen_dodges_eleven_left_multiply_the_counter_weight() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	_dodges(model, 1, LEFT, 11)
	_dodges(model, 1, RIGHT, 2)
	_dodges(model, 1, BACK, 2)
	# Act
	var prof: Array = model.profile(1)
	var mults := BossAdaptive.weight_mults(prof, {"dodge_left": "chain"})
	# Assert
	var expected := 1.0 + (11.0 / 15.0 - 0.55) / 0.45
	assert_int(prof.size()).is_equal(1)
	assert_str(str((prof[0] as Dictionary)["habit"])).is_equal("dodge_left")
	assert_float(float(mults["chain"])).is_equal_approx(expected, 0.001)
	assert_float(float(mults["chain"])).is_less_equal(2.0)


## CA-02 : sous `min_observations` esquives, aucune habitude (boss scripté pur).
func test_six_dodges_give_no_habit() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	_dodges(model, 1, LEFT, 6)
	# Act / Assert
	assert_array(model.profile(1)).is_empty()


## Edge Case : 50/50 entre deux côtés, aucun seuil franchi.
func test_even_split_gives_no_habit() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	_dodges(model, 1, LEFT, 10)
	_dodges(model, 1, RIGHT, 10)
	# Act / Assert
	assert_array(model.profile(1)).is_empty()


## F2 : toutes les esquives du même côté → force maximale, poids ×2 au plus.
func test_only_one_direction_caps_the_weight_at_double() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	_dodges(model, 1, BACK, 20)
	# Act
	var mults := BossAdaptive.weight_mults(model.profile(1), {"dodge_back": "hook"})
	# Assert
	assert_float(float(mults["hook"])).is_equal_approx(2.0, 0.0001)


## F2 : au plus deux habitudes, la seconde à 60 % de sa force (seuil abaissé pour en avoir deux).
func test_second_habit_keeps_sixty_percent_of_its_force() -> void:
	# Arrange : seuil 0,3 ; 60 % à gauche, 40 % en arrière
	var cfg := CFG.duplicate()
	cfg["threshold"] = 0.3
	var model := BossAdaptive.new(cfg)
	_dodges(model, 1, LEFT, 12)
	_dodges(model, 1, BACK, 8)
	# Act
	var prof: Array = model.profile(1)
	# Assert
	assert_int(prof.size()).is_equal(2)
	assert_str(str((prof[0] as Dictionary)["habit"])).is_equal("dodge_left")
	assert_float(float((prof[0] as Dictionary)["force"])).is_equal_approx((0.6 - 0.3) / 0.7, 0.001)
	assert_float(float((prof[1] as Dictionary)["force"])).is_equal_approx((0.4 - 0.3) / 0.7 * 0.6, 0.001)


## F3 : deux habitudes contrées par la même attaque → la plus forte compte, pas le produit.
func test_two_habits_on_one_attack_keep_the_strongest() -> void:
	# Arrange
	var prof := [{"habit": "dodge_left", "share": 0.6, "force": 0.5}, {"habit": "dodge_right", "share": 0.4, "force": 0.2}]
	# Act
	var mults := BossAdaptive.weight_mults(prof, {"dodge_left": "chain", "dodge_right": "chain"})
	# Assert
	assert_float(float(mults["chain"])).is_equal_approx(1.5, 0.0001)


## F4 : compteurs ×0,5 toutes les 180 s de partie ; une habitude peut retomber sous `min_observations`.
func test_counts_halve_every_decay_period() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	_dodges(model, 1, LEFT, 16)
	# Act
	model.advance(179.0)
	var before := model.total(1)
	model.advance(1.0)
	# Assert
	assert_float(before).is_equal(16.0)
	assert_float(model.total(1)).is_equal_approx(8.0, 0.0001)
	assert_array(model.profile(1)).is_empty()


## R8 : compteurs par joueur ; l'habitude de l'un ne touche pas l'autre.
func test_counts_are_kept_per_player() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	_dodges(model, 1, LEFT, 14)
	_dodges(model, 2, FORWARD, 3)
	# Act / Assert
	assert_int(model.profile(1).size()).is_equal(1)
	assert_array(model.profile(2)).is_empty()


## R6 : une habitude n'est annoncée qu'une fois par joueur.
func test_habit_is_announced_once() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	# Act
	var first := model.take_announcement(1, "dodge_left")
	var again := model.take_announcement(1, "dodge_left")
	var other_player := model.take_announcement(2, "dodge_left")
	# Assert
	assert_bool(first).is_true()
	assert_bool(again).is_false()
	assert_bool(other_player).is_true()


## Suspension : compteurs, annonces et horloge reviennent à l'identique, sans nouvelle annonce.
func test_snapshot_and_restore_keep_counts_and_announcements() -> void:
	# Arrange
	var model := BossAdaptive.new(CFG)
	_dodges(model, 1, LEFT, 13)
	model.advance(100.0)
	model.take_announcement(1, "dodge_left")
	var saved := JSON.parse_string(JSON.stringify(model.snapshot())) as Dictionary
	# Act
	var restored := BossAdaptive.new(CFG)
	restored.restore(saved)
	# Assert
	assert_float(restored.total(1)).is_equal(13.0)
	assert_bool(restored.take_announcement(1, "dodge_left")).is_false()
	restored.advance(80.0)
	assert_float(restored.total(1)).is_equal_approx(6.5, 0.0001)


## CA-03 : mêmes actions → même profil (aucun hasard dans l'observation).
func test_same_actions_give_same_profile() -> void:
	# Arrange
	var a := BossAdaptive.new(CFG)
	var b := BossAdaptive.new(CFG)
	for model: RefCounted in [a, b]:
		_dodges(model, 1, RIGHT, 9)
		_dodges(model, 1, FORWARD, 4)
	# Act / Assert
	assert_str(JSON.stringify(a.profile(1))).is_equal(JSON.stringify(b.profile(1)))
