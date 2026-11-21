extends GdUnitTestSuite
## Plan multijoueur E05b-c (GDD Multijoueur PVE, Améliorations : « Touche proposée », « Maquette », AM-06, AM-07,
## AM-08) : logique pure de la bande de cartes (geste du stick droit, libellés), de la réserve côté serveur (ordre) et
## du texte de l'indicateur.

const LevelupModel := preload("res://src/ui/levelup_model.gd")
const OfferLedger := preload("res://src/gameplay/items/offer_ledger.gd")
const OfferIndicator := preload("res://src/ui/offer_indicator.gd")

## Réglages du stick (valeurs de progression.json > offer_band au 2026-11-21, recopiées : limites testées).
const CFG := {"stick_deadzone": 0.5, "stick_rearm": 0.3, "stick_repeat_delay": 0.4, "stick_repeat_every": 0.25}


func test_stick_gesture_moves_one_card_then_repeats_when_held() -> void:
	var state := {}
	assert_int(LevelupModel.stick_step(state, 0.4, 0.016, CFG)).is_equal(0)    # sous la zone morte
	assert_int(LevelupModel.stick_step(state, 0.8, 0.016, CFG)).is_equal(1)    # un geste = une carte
	assert_int(LevelupModel.stick_step(state, 0.8, 0.3, CFG)).is_equal(0)
	assert_int(LevelupModel.stick_step(state, 0.8, 0.11, CFG)).is_equal(1)     # 0,41 s : défilement
	assert_int(LevelupModel.stick_step(state, 0.8, 0.2, CFG)).is_equal(0)
	assert_int(LevelupModel.stick_step(state, 0.8, 0.06, CFG)).is_equal(1)     # 0,65 s : une de plus


func test_stick_rearms_only_below_rearm_threshold() -> void:
	var state := {}
	assert_int(LevelupModel.stick_step(state, -0.9, 0.016, CFG)).is_equal(-1)
	assert_int(LevelupModel.stick_step(state, -0.35, 0.016, CFG)).is_equal(0)  # pas encore réarmé
	assert_int(LevelupModel.stick_step(state, -0.9, 0.016, CFG)).is_equal(0)
	assert_int(LevelupModel.stick_step(state, -0.1, 0.016, CFG)).is_equal(0)   # réarmé
	assert_int(LevelupModel.stick_step(state, -0.9, 0.016, CFG)).is_equal(-1)


func test_nav_text_merges_paired_bindings() -> void:
	assert_str(LevelupModel.nav_text("Molette ↑", "Molette ↓")).is_equal("Molette ↑/↓")
	assert_str(LevelupModel.nav_text("Stick D ←", "Stick D →")).is_equal("Stick D ←/→")
	assert_str(LevelupModel.nav_text("Q", "E")).is_equal("Q / E")


func test_ledger_queue_serves_rewards_first_then_levels_in_order() -> void:
	var ledger := OfferLedger.new()
	var lv2 := ledger.register(1, [], false, 2)
	var boss := ledger.register(1, [], true)
	var lv3 := ledger.register(1, [], false, 3)
	ledger.register(2, [], true)
	assert_array(ledger.queue(1)).is_equal([boss, lv2, lv3])
	assert_int(ledger.open_count(1)).is_equal(3)
	assert_int(ledger.open_count(1, true)).is_equal(1)
	assert_int(ledger.level_of(lv3)).is_equal(3)
	ledger.choose(1, boss, 0)   # liste vide : index refusé, l'offre reste ouverte
	assert_int(ledger.open_count(1)).is_equal(3)


func test_reserved_offer_title_counts_the_series() -> void:
	var model := LevelupModel.new()
	model.show_reserved({"id": 4, "kind": "level", "level": 7, "items": [{}, {}, {}]}, 1, 3, 0)
	assert_str(model.title()).is_equal("NIVEAU 7 !  (2/3)")


func test_indicator_text_names_the_key_and_the_boss_rewards() -> void:
	assert_str(OfferIndicator.text_for(0, 0, "C")).is_empty()
	assert_str(OfferIndicator.text_for(1, 0, "C")).is_equal("◆ OFFRE ×1   [C]")
	assert_str(OfferIndicator.text_for(3, 0, "LB")).is_equal("◆ OFFRES ×3   [LB]")
	assert_str(OfferIndicator.text_for(2, 1, "V")).is_equal("★ OFFRES ×2   [V]   dont 1 de boss")
