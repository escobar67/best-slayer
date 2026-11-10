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
	boss.call("_enter", 6)  # STUNNED
	var max_hp: float = boss.get("max_health")
	boss.set("health", max_hp * 0.52)
	_hero_hit(boss, max_hp)
	assert_int(int(boss.get("phase"))).is_equal(1)
	assert_int(int(boss.get("state"))).is_equal(6)
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.5, 0.01)
	var stun := BossRules.to_ticks(float((GameData.get_domain("bosses")["stagger"] as Dictionary)["stun_time"]))
	await _frames(stun + 2)
	assert_int(int(boss.get("phase"))).is_equal(2)
	assert_int(int(boss.get("state"))).is_equal(5)  # TRANSITION
