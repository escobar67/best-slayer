extends GdUnitTestSuite
## Intégration des boss scriptés dans l'arène (GDD Boss scriptés) : entrée en scène, attaques, phases, fin du combat.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var wm: Node
var player: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _spawn(boss_id: String, final := false) -> Node3D:
	wm.set("_boss_is_final", final)
	wm.call("_spawn_boss", boss_id, 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	await get_tree().physics_frame
	return boss


func _frames(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


## Story boss-001 : le boss sort de l'entrée, tire des attaques prêtes de sa phase et les prépare ≥ 30 ticks.
func test_contremaitre_leaves_intro_and_starts_telegraphed_attack() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	var intro_ticks := BossRules.to_ticks(float((boss.get("boss") as Dictionary)["intro_time"]))
	# Act
	await _frames(intro_ticks + 5)
	# Assert
	var sel: RefCounted = boss.get("selector")
	assert_int(int(boss.get("state"))).is_not_equal(0)  # plus en INTRO
	assert_array(sel.get("history")).is_not_empty()
	assert_int(int(boss.get("_windup_ticks"))).is_greater_equal(30)


func _hero_hit(target: Node, amount: float) -> int:
	return Combat.hit(target, amount, player.global_position, 0.0, {"team": "hero", "tag": "combo"})


## Story boss-002 (CA-05) : à 51 %, un coup énorme s'arrête à 50 %, 1,5 s d'invulnérabilité, puis phase 2.
func test_big_hit_stops_at_threshold_then_invulnerable_then_phase_two() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	boss.call("_enter", 1)  # CHOOSE : entrée passée
	var max_hp: float = boss.get("max_health")
	boss.set("health", max_hp * 0.51)
	var hero_hp: float = player.get("health")
	# Act
	_hero_hit(boss, max_hp)
	# Assert
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.5, 0.01)
	assert_int(int(boss.get("phase"))).is_equal(2)
	assert_bool(boss.call("is_invulnerable_now")).is_true()
	assert_int(_hero_hit(boss, 500.0)).is_equal(0)
	var transition := BossRules.to_ticks(float((boss.get("boss") as Dictionary)["phase_transition"]))
	await _frames(transition + 2)
	assert_bool(boss.call("is_invulnerable_now")).is_false()
	assert_float(float(player.get("health"))).is_equal(hero_hp)  # l'onde repousse sans dégâts


## Story boss-002 : seuil franchi pendant l'Étourdi → l'Étourdi se termine d'abord, puis la phase change.
func test_threshold_during_stun_changes_phase_after_stun() -> void:
	var boss := await _spawn("contremaitre")
	boss.call("_enter", 1)
	var max_hp: float = boss.get("max_health")
	boss.set("health", max_hp * 0.52)
	# 13 finishers légers remplissent la jauge (104) → Étourdi
	for i in 13:
		Combat.hit(boss, 1.0, player.global_position, 0.0, {"team": "hero", "tag": "finisher"})
	assert_int(int(boss.get("state"))).is_equal(6)
	_hero_hit(boss, max_hp)
	assert_int(int(boss.get("phase"))).is_equal(1)
	assert_int(int(boss.get("state"))).is_equal(6)
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.5, 0.01)
	var stun := BossRules.to_ticks(float((GameData.get_domain("bosses")["stagger"] as Dictionary)["stun_time"]))
	await _frames(stun + 2)
	assert_int(int(boss.get("phase"))).is_equal(2)
	assert_int(int(boss.get("state"))).is_equal(5)  # TRANSITION


## Story boss-003 (CA-06) : jauge pleine → Étourdi 3 s, dégâts reçus ×1,25 ; le recul ne l'interrompt pas.
func test_full_gauge_stuns_boss_and_increases_damage_taken() -> void:
	var boss := await _spawn("contremaitre")
	boss.call("_enter", 1)
	var stunned := [false]
	boss.connect("staggered", func() -> void: stunned[0] = true)
	for i in 13:
		Combat.hit(boss, 1.0, player.global_position, 30.0, {"team": "hero", "tag": "finisher"})
	assert_bool(stunned[0]).is_true()
	assert_int(int(boss.get("state"))).is_equal(6)
	var before: float = boss.get("health")
	var dealt := Combat.hit(boss, 100.0, player.global_position, 30.0, {"team": "hero", "tag": "combo"})
	assert_int(dealt).is_equal(125)
	assert_float(before - float(boss.get("health"))).is_equal(125.0)
	await _frames(BossRules.to_ticks(float((GameData.get_domain("bosses")["stagger"] as Dictionary)["stun_time"])) + 2)
	assert_int(int(boss.get("state"))).is_not_equal(6)
	assert_float(float(boss.get("stagger"))).is_equal(0.0)


## Story boss-003 (CA-07) : orbe géant frappé 2 fois → continue ; 3e coup → repart, 150 dégâts et +35 de déséquilibre.
func test_giant_orb_needs_three_hits_then_deals_150_to_mere_crachat() -> void:
	# Arrange
	var boss := await _spawn("mere_crachat")
	boss.call("_enter", 1)
	boss.set_physics_process(false)  # boss figé : seule la trajectoire de l'orbe compte
	boss.call("_fire_giant")
	var orb: Node3D = (boss.get("_giant_orbs") as Array).back()
	var dir_before: Vector3 = orb.get("direction")
	var back_to_boss := (boss.global_position + Vector3(0.0, 1.6, 0.0) - orb.global_position).normalized()
	# Act : deux coups
	orb.call("reflect", back_to_boss)
	orb.call("reflect", back_to_boss)
	# Assert : il continue vers le héros
	assert_bool(bool(orb.get("reflected"))).is_false()
	assert_vector(orb.get("direction")).is_equal(dir_before)
	# Act : troisième coup
	orb.call("reflect", back_to_boss)
	assert_bool(bool(orb.get("reflected"))).is_true()
	var before: float = boss.get("health")
	var expected := roundi(150.0 * float(player.call("stat", "damage_mult")))
	for i in 60:
		await get_tree().physics_frame
		if float(boss.get("health")) < before:
			break
	# Assert
	assert_float(before - float(boss.get("health"))).is_equal(float(expected))
	assert_float(float(boss.get("stagger"))).is_equal(35.0)


## Story boss-004 : le boss de 10:00 tiré par le directeur a les PV de son créneau en solo (5 000), puis celui de 20:00 est l'autre.
func test_mid_bosses_from_director_use_slot_health_and_differ() -> void:
	# Arrange
	var mode_cfg: Dictionary = wm.get("mode_cfg")
	if not mode_cfg.has("mid_boss_health"):
		return  # mode sans boss de mi-parcours (tranche) : rien à vérifier
	# Act
	wm.call("_start_mid_boss")
	var first := wm.get("boss") as Node3D
	await get_tree().physics_frame
	# Assert
	assert_float(float(first.get("max_health"))).is_equal(float((mode_cfg["mid_boss_health"] as Array)[0]))
	var first_id := str(first.get("boss_id"))
	first.call("_die", true)
	wm.call("_start_mid_boss")
	var second := wm.get("boss") as Node3D
	await get_tree().physics_frame
	assert_str(str(second.get("boss_id"))).is_not_equal(first_id)
	assert_float(float(second.get("damage_scale"))).is_equal(float((mode_cfg["mid_boss_damage_mult"] as Array)[1]))


## Story boss-004 : entrée retardée tant qu'aucun héros n'est vivant.
func test_intro_waits_while_no_hero_is_alive() -> void:
	player.set("_dead", true)
	var boss := await _spawn("contremaitre")
	var intro_ticks := BossRules.to_ticks(float((boss.get("boss") as Dictionary)["intro_time"]))
	await _frames(intro_ticks + 10)
	assert_int(int(boss.get("state"))).is_equal(0)  # toujours en INTRO
	player.set("_dead", false)
	await _frames(intro_ticks + 10)
	assert_int(int(boss.get("state"))).is_not_equal(0)


## Story boss-004 (CA-11) : à 32:00, un coup de 30 du boss fait 36 (rage du MatchServer).
func test_boss_damage_uses_match_rage() -> void:
	var boss := await _spawn("contremaitre")
	var server: Node = arena.get_node("MatchServer")
	var mode_cfg: Dictionary = (server.get("mode_cfg") as Dictionary).duplicate()
	mode_cfg["enrage_start"] = 1800
	mode_cfg["enrage_max"] = 2.0
	server.set("mode_cfg", mode_cfg)
	server.set("tick", 32 * 60 * 60)
	assert_float(float(boss.call("boss_damage", 30.0))).is_equal_approx(36.0, 0.01)
	server.set("tick", 45 * 60 * 60)
	assert_float(float(boss.call("boss_damage", 30.0))).is_equal_approx(60.0, 0.01)
