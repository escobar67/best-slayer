extends GdUnitTestSuite
## Lot 9 : non-régression PvE (audit d'équilibrage du 2026-12-13, T-23). Dans une vraie partie coop (aucune équipe de
## PvP), aucune règle de duel ne s'applique : coup de monstre, réapparition, soins, dash et alliés comme avant.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")

const HIT_BASE := 30.0
const KNOCKBACK := 40.0
const RESPAWN_INVULN_S := 2.0

var fixture: RefCounted
var arena: Node
var a: Node3D
var b: Node3D


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", Fixture.party(1, 1, false), "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	var heroes: Array = server.call("heroes")
	a = heroes[0]
	b = heroes[1]


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func test_coop_heroes_have_no_pvp_team_and_no_duel_profile() -> void:
	assert_str(str(a.get("pvp_team"))).is_equal("")
	assert_str(str(b.get("pvp_team"))).is_equal("")
	assert_bool((b.call("combat_profile") as Dictionary).has("invulnerable_duel")).is_false()
	# un allié ne blesse pas un allié
	assert_int(Combat.hit(b, HIT_BASE, a.global_position, 0.0, {"source": a, "team": "hero", "tag": "coop"})).is_equal(0)


func test_monster_hit_keeps_full_stun_knockback_and_iframes() -> void:
	b.set("_hurt_ticks", 0)
	b.set("_stagger_ticks", 0)
	b.set("health", float(b.get("max_health")))
	var resist := clampf(float(b.call("stat", "knockback_resist")), 0.0, 0.8)
	for i in 3:
		b.set("_hurt_ticks", 0)
		b.set("_stagger_ticks", 0)
		assert_int(Combat.hit(b, HIT_BASE, a.global_position, KNOCKBACK, {"team": "enemy", "tag": "coop_monstre"})).is_greater(0)
		assert_int(int(b.get("_stagger_ticks"))).is_equal(15)
		assert_int(int(b.get("_hurt_ticks"))).is_equal(36)
		var v: Vector3 = b.get("velocity")
		assert_float(Vector2(v.x, v.z).length()).is_equal_approx(KNOCKBACK * (1.0 - resist), 0.01)
	assert_bool(b.has_meta("pvp_controls")).is_false()
	assert_int(int(b.get("_pvp_wound_ticks"))).is_equal(0)
	assert_float(float(b.call("pvp_heal_mult"))).is_equal(1.0)
	assert_int(int(b.call("blink_ticks"))).is_equal(36)


func test_respawn_invulnerability_survives_an_attack() -> void:
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	assert_int(int(b.get("_spawn_guard_ticks"))).is_equal(0)
	assert_int(int(b.get("_duel_invuln_ticks"))).is_equal(0)
	b.call("_start_attack")
	assert_int(int(b.get("_hurt_ticks"))).is_equal(120)
	assert_int(Combat.hit(b, HIT_BASE, a.global_position, 0.0, {"team": "enemy", "tag": "coop_monstre"})).is_equal(0)


func test_second_wind_keeps_its_pve_recharge() -> void:
	b.call("_second_wind")
	assert_int(int(b.get("_breath_kills_left"))).is_equal(30)
	assert_int(int(b.get("_breath_pvp_ready_tick"))).is_equal(-1)
	assert_int(int(b.get("_duel_invuln_ticks"))).is_equal(0)
