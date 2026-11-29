extends GdUnitTestSuite
## Intégration : MatchServer est le seul propriétaire de l'état de partie (ADR-0011) — GDD Gestion de partie.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const StatBlock := preload("res://src/gameplay/stats/stat_block.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var server: Node
var player: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _kill_player() -> void:
	player.call("_die")


func test_clock_counts_ticks_at_60hz() -> void:
	var t0: int = server.tick
	for i in 60:
		await get_tree().physics_frame
	assert_int(server.tick - t0).is_between(58, 62)
	assert_float(server.clock()).is_greater(0.9)


func test_wave_manager_reads_state_from_server() -> void:
	var wm := arena.get_node("WaveManager")
	assert_int(wm.get("kills")).is_equal(server.kills)
	assert_float(wm.get("elapsed")).is_equal_approx(server.clock(), 0.02)
	assert_int(wm.get("lives_left")).is_equal(2)


## Série : +1 % de dégâts par tranche de 10 (couche add, plafond +10 %, MatchMath F5). Depuis le 2026-11-22, la couche
## add des dégâts passe par les rendements décroissants (GDD Multijoueur PVE F12 : S / (1 + S / K), K = 3, qui réduit
## toute somme positive, comme l'exemple CA-12 +2,0 → +1,2) : +0,10 → +0,0968 au niveau 1.
func test_kill_streak_adds_damage_bonus_after_ten() -> void:
	var k := float(GameData.get_domain("stats")["stats"]["damage_mult"].get("soft_cap", 0.0))
	for i in 10:
		server.register_kill()
	assert_int(server.streak).is_equal(10)
	assert_float(player.call("stat", "damage_mult")).is_equal_approx(1.0 + StatBlock.soft_capped(MatchMath.streak_damage_bonus(10), k), 0.0001)
	for i in 100:
		server.register_kill()
	assert_float(MatchMath.streak_damage_bonus(110)).is_equal_approx(0.10, 0.0001)
	assert_float(player.call("stat", "damage_mult")).is_equal_approx(1.0 + StatBlock.soft_capped(0.10, k), 0.0001)


func test_streak_expires_after_four_seconds() -> void:
	for i in 10:
		server.register_kill()
	for i in 270:
		await get_tree().physics_frame
	assert_int(server.streak).is_equal(0)
	assert_float(player.call("stat", "damage_mult")).is_equal_approx(1.0, 0.0001)


func test_first_death_respawns_in_three_seconds_with_invulnerability() -> void:
	_kill_player()
	assert_int(server.respawns_left()).is_equal(1)
	assert_bool(server.respawn_pending()).is_true()
	for i in 200:
		await get_tree().physics_frame
	assert_bool(server.respawn_pending()).is_false()
	assert_bool(player.get("_dead")).is_false()
	assert_float(player.get("health")).is_equal(player.get("max_health"))
	assert_int(Combat.hit(player, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_equal(0)  # invulnérable à l'apparition


func test_third_death_is_defeat() -> void:
	var ended := []
	server.match_ended.connect(func(o: int, r: String, why: String) -> void: ended.append([o, r, why]))
	for i in 3:
		_kill_player()
		for f in 200:
			await get_tree().physics_frame
	assert_int(server.outcome).is_equal(MatchMath.Outcome.DEFEAT)
	assert_int(ended.size()).is_equal(1)
	assert_str(ended[0][1]).is_equal("lost")


func test_open_offer_freezes_respawn_delay() -> void:
	_kill_player()
	server.offer_open = true
	for i in 240:
		await get_tree().physics_frame
	assert_bool(server.respawn_pending()).is_true()
	server.offer_open = false
	for i in 200:
		await get_tree().physics_frame
	assert_bool(server.respawn_pending()).is_false()


func test_victory_wins_over_defeat_in_same_tick() -> void:
	server.win()
	server.lose("late")
	assert_int(server.outcome).is_equal(MatchMath.Outcome.VICTORY)
	assert_str(server.result).is_equal("won")


func test_abandon_counts_as_defeat_and_is_final() -> void:
	server.abandon()
	assert_str(server.result).is_equal("abandoned")
	server.win()
	assert_str(server.result).is_equal("abandoned")
	assert_bool(server.is_over()).is_true()


func test_game_stops_advancing_after_end() -> void:
	server.abandon()
	var t: int = server.tick
	for i in 30:
		await get_tree().physics_frame
	assert_int(server.tick).is_equal(t)


func test_safe_point_is_far_from_enemies() -> void:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = Vector3(0, 0.3, 0)
	await get_tree().physics_frame
	var p: Vector3 = server.safe_point()
	assert_float(p.distance_to(Vector3(0, 0.3, 0))).is_greater_equal(10.0)


func test_data_version_and_hash_are_frozen_at_start() -> void:
	assert_int(server.data_version).is_equal(GameData.data_version)
	assert_str(server.content_hash).is_not_empty()


func test_client_events_are_ignored() -> void:
	Rng.authority_override = 0  # ce processus n'est pas le serveur
	var kills_before: int = server.kills
	server.register_kill()
	server.win()
	assert_int(server.kills).is_equal(kills_before)
	assert_bool(server.is_over()).is_false()
	assert_int(Combat.hit(player, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_equal(0)


## GDD Objets R3 / story objets-002 : compteur de relances côté serveur, refus à 0, sauvegardé.
func test_rerolls_are_owned_by_server() -> void:
	var total: int = server.rerolls_total()
	for i in total:
		assert_bool(server.try_reroll()).is_true()
	assert_bool(server.try_reroll()).is_false()
	assert_int(server.rerolls_left()).is_equal(0)
	assert_int(int(server.snapshot()["rerolls_used"])).is_equal(total)
	Rng.authority_override = 0
	server.restore({"rerolls_used": 0})
	assert_bool(server.try_reroll()).is_false()  # client : refusé


func test_reroll_stream_does_not_change_next_offers() -> void:
	const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
	Rng.begin_match(31337)
	ItemDB.roll_choices(3, {}, "loot:1")
	var expected := ItemDB.roll_choices(3, {}, "loot:1").map(func(i): return i["id"])
	Rng.begin_match(31337)
	ItemDB.roll_choices(3, {}, "loot:1")
	ItemDB.roll_choices(3, {}, server.reroll_stream(1))   # une relance entre les deux
	var got := ItemDB.roll_choices(3, {}, "loot:1").map(func(i): return i["id"])
	assert_array(got).is_equal(expected)
