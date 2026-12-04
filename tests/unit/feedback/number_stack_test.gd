# Audit point 35 (2026-12-04) : chiffres de dégâts décrochés de leur cible (jusqu'à ~700 px). Le placement borne
# l'écart horizontal (`hero_readability.numbers.max_side_px`) et une rafale sur une même cible fusionne dans un seul
# chiffre (`numbers.stack_merge_s`) au lieu d'en écarter plusieurs. GDD Feedback & juice R5, R-M5.
extends GdUnitTestSuite

const M := preload("res://src/core/feedback/damage_number_model.gd")
const NumberLayout := preload("res://src/core/feedback/number_layout.gd")
const ANCHOR := Vector2(960.0, 400.0)
## Chiffre critique large (« 1234! », police 64 vue de près) : 5 caractères × 0,6 × 110 px.
const CRIT_SIZE := Vector2(330.0, 110.0)


func _cfg() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))


func _numbers() -> Dictionary:
	return _cfg()["numbers"]


func _layout() -> Dictionary:
	return _cfg()["hero_readability"]["numbers"]


func _model() -> RefCounted:
	var n := _numbers()
	return M.new(float(n["merge_window_s"]), float(n["merge_max_s"]), float(n.get("stack_merge_s", 0.0)))


func test_data_bounds_side_offset_and_stack_window() -> void:
	var n := _numbers()
	var side := float(_layout().get("max_side_px", INF))
	assert_float(side).is_greater(0.0)
	assert_float(side).is_less_equal(120.0)
	assert_float(float(n.get("stack_merge_s", 0.0))).is_greater(float(n["merge_window_s"]))
	assert_float(float(n["stack_merge_s"])).is_less_equal(float(n["merge_max_s"]))


## Rafale de N coups critiques larges sur une cible : chaque chiffre est placé face aux précédents encore visibles ;
## aucun ne s'écarte de plus de max_side_px de côté ni de max_up_px vers le haut.
func test_burst_on_one_target_never_drifts_past_side_bound() -> void:
	var lc := _layout()
	var side := float(lc["max_side_px"])
	var up := float(lc["max_up_px"])
	var occupied: Array[Rect2] = []
	var worst := 0.0
	for i in 12:
		var off := NumberLayout.place(ANCHOR, CRIT_SIZE, occupied, float(lc["gap_px"]), 0.0, up, side)
		worst = maxf(worst, absf(off.x))
		assert_float(-off.y).is_less_equal(up)
		occupied.append(Rect2(ANCHOR + off - CRIT_SIZE * 0.5, CRIT_SIZE))
	assert_float(worst).is_less_equal(side)


func test_unbounded_side_keeps_old_behaviour() -> void:
	var occupied: Array[Rect2] = [Rect2(ANCHOR - CRIT_SIZE * 0.5, CRIT_SIZE)]
	var off := NumberLayout.place(ANCHOR, CRIT_SIZE, occupied, 4.0, 0.0, 70.0)
	assert_float(absf(off.x)).is_greater(90.0)


## Cadence d'attaque de 0,35 s (pause plus longue que merge_window_s) : les coups fusionnent dans un chiffre tant
## qu'ils tombent dans stack_merge_s du premier, au lieu d'ouvrir un chiffre par coup.
func test_attack_cadence_merges_instead_of_stacking() -> void:
	var m := _model()
	var opened := 0
	var last := {}
	for i in 6:
		last = m.add(9, 10.0 + i * 0.35, 10.0)
		if not bool(last["merge"]):
			opened += 1
	assert_int(opened).is_equal(3)
	assert_int(int(last["hits"])).is_equal(2)
	assert_float(float(last["total"])).is_equal(20.0)


func test_stack_still_capped_by_merge_max() -> void:
	var m := _model()
	var n := _numbers()
	m.add(3, 0.0, 10.0)
	assert_bool(m.add(3, float(n["merge_max_s"]) + 0.01, 10.0)["merge"]).is_false()


## Un critique fusionné garde son jaune et son « ! » : il reste distinct des chiffres ordinaires.
func test_stacked_crit_stays_visually_distinct() -> void:
	var m := _model()
	m.add(5, 0.0, 10.0)
	var r: Dictionary = m.add(5, 0.3, 30.0, true)
	assert_bool(bool(r["merge"])).is_true()
	assert_bool(bool(r["crit"])).is_true()
	assert_str(M.text_for(float(r["total"]), true)).is_equal("40!")
	var colors: Dictionary = _numbers()["colors"]
	assert_str(M.color_for("physique", true, false, colors).to_html(false)).is_equal(str(colors["crit"]).trim_prefix("#").to_lower())


func test_prune_keeps_number_open_during_stack_window() -> void:
	var m := _model()
	m.add(4, 0.0, 10.0)
	m.prune(0.3)
	assert_int(m.open_count()).is_equal(1)
	m.prune(1.0)
	assert_int(m.open_count()).is_equal(0)
