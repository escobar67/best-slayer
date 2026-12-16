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
