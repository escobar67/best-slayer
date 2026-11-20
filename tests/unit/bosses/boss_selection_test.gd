extends GdUnitTestSuite
## Story boss-001 — Sélection des attaques (GDD Boss scriptés R4, F3 ; CA-04, CA-13 en logique).

const Selector := preload("res://src/gameplay/bosses/boss_attack_selector.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const BOSS_IDS := ["contremaitre", "mere_crachat", "grand_recycleur"]
const DRAWS := 10000


func _bosses() -> Dictionary:
	return GameData.get_domain("bosses")


func _selector(boss_id: String) -> RefCounted:
	var all := _bosses()
	return Selector.new((all[boss_id] as Dictionary)["attacks"], all["selection"])


func _phase_count(boss_id: String) -> int:
	var b: Dictionary = _bosses()[boss_id]
	return (b["phases"] as Array).size() + 1 if b.has("phases") else 2


func test_10000_draws_never_three_in_a_row_and_only_ready_attacks_of_phase() -> void:  # CA-04
	# Arrange : 10 000 tirages répartis sur chaque boss et chaque phase
	var env := GameRng.new(99)
	var bad: Array[String] = []
	var total := 0
	for boss_id: String in BOSS_IDS:
		for phase in range(1, _phase_count(boss_id) + 1):
			var sel: RefCounted = _selector(boss_id)
			var rng := GameRng.new(1234 + phase)
			var streak := 0
			var last := ""
			for i in DRAWS / 7 + 1:
				var dist := env.range_f(0.0, 20.0)
				var ready: Array[String] = sel.ready_attacks(phase, dist)
				# Act
				var id: String = sel.choose(rng, phase, dist)
				total += 1
				# Assert (collecte)
				if id == "":
					if not ready.is_empty():
						bad.append("%s phase %d : rien tiré alors que %s prêt" % [boss_id, phase, ready])
				else:
					if not ready.has(id):
						bad.append("%s phase %d : %s pas prête" % [boss_id, phase, id])
					var a: Dictionary = sel.attacks[id]
					if phase < int(a.get("min_phase", 1)) or phase > int(a.get("max_phase", 99)):
						bad.append("%s phase %d : %s hors phase" % [boss_id, phase, id])
					streak = streak + 1 if id == last else 1
					last = id
					if streak >= 3:
						bad.append("%s : %s trois fois de suite" % [boss_id, id])
				for t in env.int_range(40, 160):
					sel.tick()
	assert_int(total).is_greater_equal(DRAWS)
	assert_array(bad).is_empty()


func test_last_attack_weight_is_halved() -> void:
	var sel: RefCounted = Selector.new({"a": {"weight": 4}, "b": {"weight": 2}}, {"repeat_weight_mult": 0.5, "max_repeats": 2})
	sel.record("a")
	assert_float(sel.weight_of("a")).is_equal(2.0)
	assert_float(sel.weight_of("b")).is_equal(2.0)


func test_single_attack_after_two_uses_is_not_ready() -> void:
	var sel: RefCounted = Selector.new({"a": {"weight": 1}}, {"repeat_weight_mult": 0.5, "max_repeats": 2})
	var rng := GameRng.new(5)
	assert_str(sel.choose(rng, 1, 1.0)).is_equal("a")
	assert_str(sel.choose(rng, 1, 1.0)).is_equal("a")
	# Troisième fois interdite : rien de prêt → le boss se repositionne (F3)
	assert_str(sel.choose(rng, 1, 1.0)).is_equal("")


func test_empty_choice_consumes_no_draw() -> void:
	var sel: RefCounted = Selector.new({"a": {"weight": 1, "min_phase": 2}}, {})
	var rng := GameRng.new(77)
	var before := rng.get_state()
	assert_str(sel.choose(rng, 1, 1.0)).is_equal("")
	assert_int(rng.get_state()).is_equal(before)


func test_cooldown_blocks_until_elapsed_in_ticks() -> void:
	var sel: RefCounted = Selector.new({"a": {"weight": 1, "cooldown": 1.0}, "b": {"weight": 1}}, {})
	sel.record("a")
	for i in 59:
		sel.tick()
	assert_bool(sel.ready_attacks(1, 0.0).has("a")).is_false()
	sel.tick()
	assert_bool(sel.ready_attacks(1, 0.0).has("a")).is_true()


func test_range_condition_filters_attacks() -> void:
	var sel: RefCounted = Selector.new({"near": {"weight": 1, "max_range": 9.0}, "far": {"weight": 1, "min_range": 5.0}}, {})
	assert_array(sel.ready_attacks(1, 3.0)).contains_exactly(["near"])
	assert_array(sel.ready_attacks(1, 12.0)).contains_exactly(["far"])
	assert_array(sel.ready_attacks(1, 7.0)).contains_exactly(["far", "near"])


func test_phase_attacks_unlock_for_final_boss() -> void:
	var sel: RefCounted = _selector("grand_recycleur")
	assert_bool(sel.ready_attacks(1, 3.0).has("saws")).is_false()
	assert_bool(sel.ready_attacks(2, 3.0).has("saws")).is_true()
	assert_bool(sel.ready_attacks(2, 3.0).has("meltdown")).is_false()
	assert_bool(sel.ready_attacks(3, 3.0).has("meltdown")).is_true()


func test_same_seed_same_inputs_gives_same_attack_sequence() -> void:  # CA-13 (logique)
	var seqs: Array = []
	for run in 3:
		var sel: RefCounted = _selector("contremaitre")
		var rng := GameRng.new(2026 if run < 2 else 2027)
		var seq: Array[String] = []
		for i in 200:
			seq.append(sel.choose(rng, 1 + int(i >= 100), float(i % 15)))
			for t in 90:
				sel.tick()
		seqs.append(seq)
	assert_array(seqs[0]).is_equal(seqs[1])
	assert_array(seqs[0]).is_not_equal(seqs[2])
