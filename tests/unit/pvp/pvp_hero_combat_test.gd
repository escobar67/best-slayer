extends GdUnitTestSuite
## Branchement du duel entre héros sur Combat.apply : équipes de PvP différentes = touche, mêmes équipes = non.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const Hook := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")


class FakeHero extends Node3D:
	var pvp_team := ""
	var hero_id := "fantassin"
	var max_health := 200.0
	var taken := 0


func _hero(team: String) -> FakeHero:
	var h := FakeHero.new()
	h.pvp_team = team
	return auto_free(h)


func _packet(src: Node, base: float) -> RefCounted:
	var p := DamagePacket.make(base, Vector3.ZERO)
	p.source = src
	p.team = "hero"
	return p


func test_different_pvp_teams_are_a_duel() -> void:
	assert_bool(Hook.is_duel(_packet(_hero("rouge"), 10.0), _hero("bleu"))).is_true()


func test_same_team_or_no_team_is_not_a_duel() -> void:
	assert_bool(Hook.is_duel(_packet(_hero("rouge"), 10.0), _hero("rouge"))).is_false()
	assert_bool(Hook.is_duel(_packet(_hero(""), 10.0), _hero(""))).is_false()


func test_duel_damage_is_scaled_down_and_capped() -> void:
	var a := _hero("rouge")
	var b := _hero("bleu")
	var kept := Hook.final_damage(_packet(a, 1000.0), b, 1000, 0)
	# 1000 × 0,17 × 0,99 × 1,15 ≈ 194, amorti à 30 % de 200 PV
	assert_int(kept).is_equal(60)


func test_hit_query_flag_is_off_by_default() -> void:
	assert_bool(preload("res://src/gameplay/combat/hit_query.gd").pvp_active).is_false()


func test_slots_split_into_two_teams() -> void:
	assert_str(Hook.team_for_slot(1)).is_equal("rouge")
	assert_str(Hook.team_for_slot(2)).is_equal("bleu")
	assert_str(Hook.team_for_slot(3)).is_equal("rouge")
	assert_str(Hook.team_for_slot(4)).is_equal("bleu")


# Lot 1 (PVP-LOT1) : états statiques remis à leur valeur hors partie (pas de fuite entre parties ni entre tests).
func test_reset_match_state_clears_both_static_flags() -> void:
	var hit_query := preload("res://src/gameplay/combat/hit_query.gd")
	hit_query.pvp_active = true
	Hook.duels_open = false
	Hook.reset_match_state()
	assert_bool(hit_query.pvp_active).is_false()
	assert_bool(Hook.duels_open).is_true()


# Lot 1 : les salves closes d'une victime sont purgées quand une nouvelle commence.
func test_closed_salvos_are_purged() -> void:
	var a := _hero("rouge")
	var b := _hero("bleu")
	for i in 20:
		var p := _packet(a, 10.0)
		p.tag = "coup_%d" % i
		Hook.final_damage(p, b, 10, i * 1000)
	assert_int((b.get_meta("pvp_salvos") as Dictionary).size()).is_equal(1)


# --- Lot 9 v2 : seuls les héros se battent en duel ; le Fanal garde ses règles ---

## Structure d'équipe (comme le Fanal) : porte `pvp_team` mais n'est pas un héros.
class FakeStructure extends Node3D:
	var pvp_team := "bleu"
	var received := 0

	func combat_profile() -> Dictionary:
		return {"armor": 0.0, "resist": {}, "invulnerable": false, "dead": false, "team": "structure"}

	func on_damage(amount: int, _packet: RefCounted) -> void:
		received += amount


func test_structure_with_a_team_is_not_a_duel_target() -> void:
	var structure: FakeStructure = auto_free(FakeStructure.new())
	assert_bool(Hook.is_duel(_packet(_hero("rouge"), 10.0), structure)).is_false()


func test_hero_hits_a_team_structure_at_full_damage() -> void:
	# Arrange : mêmes coups que sur un héros adverse, mais sur une structure d'équipe
	var rng := preload("res://src/core/rng.gd")
	rng.authority_override = 1
	var structure: FakeStructure = auto_free(FakeStructure.new())
	var attacker := _hero("rouge")
	# Act : cinq gros coups de suite (un duel les aurait mis à l'échelle ×0,17 puis ramenés à 0 par le plafond)
	var dealt: Array = []
	for i in 5:
		dealt.append(Combat.hit(structure, 100.0, Vector3.ZERO, 0.0, {"source": attacker, "team": "hero", "tag": "structure"}))
	rng.authority_override = -1
	# Assert : chaque coup arrive en entier
	assert_array(dealt).is_equal([100, 100, 100, 100, 100])
	assert_int(structure.received).is_equal(500)
	assert_bool(structure.has_meta("pvp_burst")).is_false()


# Analyse du 2026-12-21 : réglages de combat d'un mode (Manches) et plafond de perte compté par attaquant.
func test_mode_override_replaces_common_keys_and_is_cleared() -> void:
	Hook.mode_override = {"damage_scale": 0.5}
	var merged: Dictionary = Hook._cfg()
	Hook.mode_override = {}
	assert_float(float(merged["damage_scale"])).is_equal(0.5)
	assert_float(float(Hook._cfg()["damage_scale"])).is_not_equal(0.5)


func test_attacker_scope_gives_each_attacker_its_own_burst_window() -> void:
	var a := _hero("rouge")
	var c := _hero("rouge")
	var b := _hero("bleu")
	assert_object(Hook._burst(b, a)).is_not_same(Hook._burst(b, c))
	assert_object(Hook._burst(b, a)).is_same(Hook._burst(b, a))
	assert_object(Hook._burst(b)).is_not_same(Hook._burst(b, a))
