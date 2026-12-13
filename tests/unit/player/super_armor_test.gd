extends GdUnitTestSuite
## Super-armure du combo : seuls les ennemis listés et les boss coupent l'attaque du héros (questionnaire 2026-12-13).

const HeroHurt := preload("res://src/gameplay/player/hero_hurt.gd")
const GameData := preload("res://src/core/game_data.gd")

var cfg: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("hero_controller").get("super_armor", {})


func _enemy(id: String, boss := false) -> Node:
	var n := Node3D.new()
	n.set_script(preload("res://tests/unit/player/stub_enemy_id.gd"))
	n.set("enemy_id", id)
	if boss:
		n.add_to_group("boss")
	return auto_free(n)


func test_data_lists_tank_and_petard() -> void:
	assert_bool(bool(cfg.get("enabled", false))).is_true()
	assert_array(cfg["interrupters"]).contains_exactly(["tank", "petard"])


func test_faucheur_does_not_interrupt_a_combo() -> void:
	assert_bool(HeroHurt.keeps_attack(true, _enemy("faucheur"), cfg)).is_true()


func test_tank_and_petard_interrupt() -> void:
	assert_bool(HeroHurt.keeps_attack(true, _enemy("tank"), cfg)).is_false()
	assert_bool(HeroHurt.keeps_attack(true, _enemy("petard"), cfg)).is_false()


func test_boss_interrupts() -> void:
	assert_bool(HeroHurt.keeps_attack(true, _enemy("faucheur", true), cfg)).is_false()


func test_not_attacking_is_staggered_as_before() -> void:
	assert_bool(HeroHurt.keeps_attack(false, _enemy("faucheur"), cfg)).is_false()


func test_unknown_source_interrupts() -> void:
	assert_bool(HeroHurt.keeps_attack(true, null, cfg)).is_false()
