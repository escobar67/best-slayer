extends GdUnitTestSuite
## Couvre : GDD Héros & compétences F2, R4, CA-05 — jauge d'ultime en modèle pur. Story heros-et-competences-001.
## Les gains viennent des fiches `assets/data/heroes/<id>.json` (bloc `ultimate`), jamais du code.

const UltimateGauge := preload("res://src/gameplay/player/ultimate_gauge.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")


func _gauge(hero_id := "fantassin") -> RefCounted:
	var g: RefCounted = UltimateGauge.new()
	g.configure(Roster.data(hero_id).get("ultimate", {}))
	return g


func test_fantassin_gains_match_gdd_f2() -> void:
	var g := _gauge()
	assert_float(g.gains["hit"]).is_equal(0.5)
	assert_float(g.gains["kill"]).is_equal(1.0)
	assert_float(g.gains["burst"]).is_equal(5.0)
	assert_float(g.gains["interrupt"]).is_equal(10.0)
	assert_float(g.damage_gain).is_equal(1.0)
	assert_float(g.max_charge).is_equal(100.0)


## CA-05 avec les valeurs F2 du 2026-11-08 : 20 × 0,5 + 10 × 1 + 1 × 10 = 30
## (le texte du CA, écrit avec les anciennes valeurs +1/+3, annonce 60).
func test_twenty_hits_ten_kills_one_interrupt_give_thirty() -> void:
	var g := _gauge()
	for i in 20:
		g.gain_hit("combo")
	g.gain("kill", 10)
	g.gain("interrupt")
	assert_float(g.charge).is_equal_approx(30.0, 0.0001)


func test_gauge_is_capped_and_filled_emits_once() -> void:
	var g := _gauge()
	var fills := [0]
	g.filled.connect(func() -> void: fills[0] += 1)
	g.add(95.0)
	g.gain("interrupt")
	g.gain("interrupt")
	assert_float(g.charge).is_equal(100.0)
	assert_int(fills[0]).is_equal(1)


func test_ultimate_hits_do_not_fill_gauge() -> void:
	for id in Roster.IDS:
		var g := _gauge(id)
		assert_array(g.ultimate_tags).is_not_empty()
		for tag in g.ultimate_tags:
			assert_float(g.gain_hit(tag)).is_equal(0.0)
		assert_float(g.charge).is_equal(0.0)


func test_damage_taken_counts_whole_slices_of_five() -> void:
	var g := _gauge()
	g.take_damage(4.0)
	assert_float(g.charge).is_equal(0.0)
	g.take_damage(7.0)   # 11 cumulés → 2 tranches
	assert_float(g.charge).is_equal(2.0)
	g.take_damage(4.0)   # reliquat 1 + 4 = 5 → 1 tranche
	assert_float(g.charge).is_equal(3.0)


func test_consume_only_when_full_and_empties() -> void:
	var g := _gauge()
	g.add(99.0)
	assert_bool(g.consume()).is_false()
	assert_float(g.charge).is_equal(99.0)
	g.add(1.0)
	assert_bool(g.consume()).is_true()
	assert_float(g.charge).is_equal(0.0)


func test_gauge_never_drains_on_its_own_and_resets_at_match_end() -> void:
	var g := _gauge()
	g.add(42.0)
	assert_float(g.charge).is_equal(42.0)
	g.reset()
	assert_float(g.charge).is_equal(0.0)


func test_every_hero_declares_gdd_gains() -> void:
	for id in Roster.IDS:
		var g := _gauge(id)
		assert_float(g.gains["hit"]).override_failure_message("%s : gain_hit" % id).is_equal(0.5)
		assert_float(g.gains["kill"]).override_failure_message("%s : gain_kill" % id).is_equal(1.0)
		assert_float(g.gains["interrupt"]).override_failure_message("%s : gain_interrupt" % id).is_equal(10.0)
		assert_float(g.damage_gain).override_failure_message("%s : gain_per_5_damage_taken" % id).is_equal(1.0)
