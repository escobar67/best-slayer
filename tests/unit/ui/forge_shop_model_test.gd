extends GdUnitTestSuite
## Logique d'affichage de l'écran du Forgeron (refonte 2026-11-13) : états des voies, pastilles, verrou des
## mutations, morceaux de coût. GDD : design/gdd/artisanat-d-objets.md.

const Model := preload("res://src/ui/forge_shop_model.gd")
const MUTATIONS := {"gold": 75, "bones": 1, "ranks": [2, 4], "list": {"tranchant": {}, "resonance": {}}}


func test_track_status_open_mastered_and_weapon_max() -> void:
	assert_str(Model.track_status({"rank": 1, "max": 3}, 1, 7)).is_equal(Model.TRACK_OPEN)
	assert_str(Model.track_status({"rank": 3, "max": 3}, 3, 7)).is_equal(Model.TRACK_MASTERED)
	assert_str(Model.track_status({"rank": 1, "max": 3}, 7, 7)).is_equal(Model.TRACK_WEAPON_MAX)


func test_pips_mark_owned_ranks() -> void:
	assert_array(Model.pips(1, 3)).is_equal([true, false, false])
	assert_array(Model.pips(0, 0)).is_empty()


func test_mutation_gate_collapses_to_one_sentence_below_rank_two() -> void:
	var gate := Model.mutation_gate({"rank": 1, "mutations": []}, MUTATIONS)
	assert_bool(gate["collapsed"]).is_true()
	assert_bool(gate["locked"]).is_true()
	assert_int(gate["required"]).is_equal(2)


func test_mutation_gate_opens_at_rank_two() -> void:
	var gate := Model.mutation_gate({"rank": 2, "mutations": []}, MUTATIONS)
	assert_bool(gate["collapsed"]).is_false()
	assert_bool(gate["locked"]).is_false()


func test_mutation_gate_second_mutation_waits_for_rank_four_without_collapsing() -> void:
	var gate := Model.mutation_gate({"rank": 2, "mutations": ["tranchant"]}, MUTATIONS)
	assert_bool(gate["locked"]).is_true()
	assert_bool(gate["collapsed"]).is_false()
	assert_int(gate["required"]).is_equal(4)


func test_mutation_gate_complete_when_every_mutation_is_active() -> void:
	var gate := Model.mutation_gate({"rank": 4, "mutations": ["tranchant", "resonance"]}, MUTATIONS)
	assert_bool(gate["complete"]).is_true()
	assert_bool(gate["locked"]).is_false()


func test_cost_parts_keep_order_and_skip_zero() -> void:
	assert_array(Model.cost_parts({"ferrite": 2, "gold": 56})).is_equal([[56, "gold"], [2, "ferrite"]])
	assert_array(Model.cost_parts({"gold": 75, "bones": 1, "ferrite": 0})).is_equal([[75, "gold"], [1, "bones"]])


func test_split_detail_keeps_before_after_on_one_line_and_moves_detail_below() -> void:
	var parts := Model.split_detail("52 (−34 % dégâts physiques)", "62 (−38 % dégâts physiques)")
	assert_str(parts["before"]).is_equal("52")
	assert_str(parts["after"]).is_equal("62")
	assert_str(parts["detail"]).is_equal("−34 % → −38 % dégâts physiques")
	assert_str(parts["detail_before"]).is_equal("−34 % dégâts physiques")


func test_split_detail_without_parentheses_changes_nothing() -> void:
	var parts := Model.split_detail("2,50 m", "3,08 m")
	assert_str(parts["before"]).is_equal("2,5 m")
	assert_str(parts["after"]).is_equal("3,08 m")
	assert_str(parts["detail"]).is_empty()


func test_tidy_number_drops_useless_decimals_only() -> void:
	assert_str(Model.tidy_number("32,00 pts")).is_equal("32 pts")
	assert_str(Model.tidy_number("7,80 PV")).is_equal("7,8 PV")
	assert_str(Model.tidy_number("×1,25")).is_equal("×1,25")
	assert_str(Model.tidy_number("+10,2 % et 6,00 PV")).is_equal("+10,2 % et 6 PV")
	assert_str(Model.tidy_number("52")).is_equal("52")


# --- Fiche v3 de l'onglet Arme (2026-12-14) ---

const OFFER := {"tracks": [{"id": "a", "label": "A", "rank": 3, "max": 3, "stats": {"x": 1}},
	{"id": "b", "label": "B", "rank": 1, "max": 3, "stats": {"sword_reach_mult": 0.1}}]}


func test_sheet_rows_lists_tracks_then_one_locked_line_below_rank_two() -> void:
	var rows := Model.sheet_rows(OFFER, {"rank": 1, "mutations": []}, MUTATIONS, "track:")
	assert_int(rows.size()).is_equal(3)
	assert_str(str(rows[0]["action"])).is_equal("track:a")
	assert_bool(bool(rows[0]["done"])).is_true()
	assert_str(str(rows[2]["kind"])).is_equal("locked")
	assert_int(int(rows[2]["required"])).is_equal(2)


func test_sheet_rows_lists_each_mutation_once_unlocked() -> void:
	var rows := Model.sheet_rows(OFFER, {"rank": 2, "mutations": ["tranchant"]}, MUTATIONS, "track:")
	assert_int(rows.size()).is_equal(4)
	assert_str(str(rows[2]["action"])).is_equal("tranchant")
	assert_bool(bool(rows[2]["done"])).is_true()
	assert_bool(bool(rows[3]["done"])).is_false()


func test_sheet_pick_keeps_choice_else_first_open_track() -> void:
	var rows := Model.sheet_rows(OFFER, {"rank": 1, "mutations": []}, MUTATIONS, "track:")
	assert_int(Model.sheet_pick(rows, "track:a")).is_equal(0)
	assert_int(Model.sheet_pick(rows, "")).is_equal(1)
	assert_int(Model.sheet_pick([], "")).is_equal(-1)


func test_first_number_reads_comma_decimals_and_reach_flag() -> void:
	assert_float(Model.first_number("3,08 m")).is_equal_approx(3.08, 0.0001)
	assert_float(Model.first_number("×1,23")).is_equal_approx(1.23, 0.0001)
	assert_float(Model.first_number("—")).is_equal(0.0)
	assert_bool(Model.is_reach({"sword_reach_mult": 0.1})).is_true()
	assert_bool(Model.is_reach({"skill_damage_mult": 0.25})).is_false()
