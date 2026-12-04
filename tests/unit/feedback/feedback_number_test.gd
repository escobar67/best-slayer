# Story feedback-002 : chiffres de dégâts colorés et regroupés (GDD Feedback & juice CA-04, CA-05, R2, R5).
extends GdUnitTestSuite

const M := preload("res://src/core/feedback/damage_number_model.gd")
const WINDOW := 0.25


func _colors() -> Dictionary:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))
	return cfg["numbers"]["colors"]


func test_eight_hits_in_02s_merge_into_one_number_with_sum() -> void:
	var m: RefCounted = M.new(WINDOW)
	var shown := 0
	var last := {}
	for i in 8:
		last = m.add(42, 10.0 + i * 0.025, 5.0)
		if not bool(last["merge"]):
			shown += 1
	assert_int(shown).is_equal(1)
	assert_float(float(last["total"])).is_equal(40.0)
	assert_int(int(last["hits"])).is_equal(8)


func test_hits_after_window_open_new_number() -> void:
	var m: RefCounted = M.new(WINDOW)
	m.add(1, 0.0, 10.0)
	assert_bool(m.add(1, 0.30, 10.0)["merge"]).is_false()


## Retour du test coop du 2026-12-03 : un boss frappé sans pause par 3 joueurs gardait un seul chiffre sans fin.
func test_continuous_hits_open_new_number_after_max_span() -> void:
	# Arrange : un coup tous les 0,1 s pendant 2 s (fenêtre jamais close), regroupement limité à 0,55 s
	var m: RefCounted = M.new(WINDOW, 0.55)
	var opened := 0
	var biggest := 0.0
	# Act
	for i in 20:
		var r: Dictionary = m.add(7, i * 0.1, 100.0)
		if not bool(r["merge"]):
			opened += 1
		biggest = maxf(biggest, float(r["total"]))
	# Assert : un nouveau chiffre toutes les 0,6 s (6 coups), jamais un seul chiffre pour les 20
	assert_int(opened).is_equal(4)
	assert_float(biggest).is_equal(600.0)


func test_data_limits_merge_span() -> void:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))
	assert_float(float(cfg["numbers"]["merge_max_s"])).is_greater(0.0)


func test_different_targets_never_merge() -> void:
	var m: RefCounted = M.new(WINDOW)
	m.add(1, 0.0, 10.0)
	assert_bool(m.add(2, 0.01, 10.0)["merge"]).is_false()


func test_crit_is_sticky_in_merged_number() -> void:
	var m: RefCounted = M.new(WINDOW)
	m.add(1, 0.0, 10.0, true)
	assert_bool(m.add(1, 0.05, 10.0, false)["crit"]).is_true()


func test_colors_by_type_follow_art_bible() -> void:
	var c := _colors()
	assert_str(M.color_for("feu", false, false, c).to_html(false)).is_equal("ff8a1f")
	assert_str(M.color_for("foudre", false, false, c).to_html(false)).is_equal("3fa8ff")
	assert_str(M.color_for("faille", false, false, c).to_html(false)).is_equal("9b4dff")
	assert_str(M.color_for("physique", false, false, c).to_html(false)).is_equal("ffffff")


func test_physical_crit_is_yellow_with_bang() -> void:
	var c := M.color_for("physique", true, false, _colors())
	assert_float(c.r).is_greater(0.9)
	assert_float(c.b).is_less(0.4)  # jaune
	assert_str(M.text_for(44.0, true)).is_equal("44!")
	assert_str(M.text_for(22.0, false)).is_equal("22")


func test_heavily_reduced_hit_is_grey() -> void:
	assert_bool(M.is_reduced(4.0, 20.0, 0.5)).is_true()
	assert_bool(M.is_reduced(15.0, 20.0, 0.5)).is_false()
	assert_bool(M.is_reduced(5.0, 0.0, 0.5)).is_false()  # brut inconnu : jamais gris
	assert_str(M.color_for("feu", false, true, _colors()).to_html(false)).is_equal("9aa0a6")


func test_raw_damage_matches_combat_steps() -> void:
	assert_float(M.raw_damage(10.0, 1.5, true, 2.0)).is_equal(30.0)
	assert_float(M.raw_damage(10.0, 1.5, false, 2.0)).is_equal(15.0)


func test_service_spawns_single_label_for_burst() -> void:
	var holder: Node3D = auto_free(Node3D.new())
	add_child(holder)
	var target := Node3D.new()
	holder.add_child(target)
	var fb := get_tree().root.get_node("Feedback")
	for i in 8:
		fb.call("number", target, Vector3.ZERO, 5.0, "foudre", false, 5.0)
	var labels := holder.get_children().filter(func(c: Node) -> bool: return c is Label3D)
	assert_int(labels.size()).is_equal(1)
	assert_str((labels[0] as Label3D).text).is_equal("40")
