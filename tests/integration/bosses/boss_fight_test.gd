extends GdUnitTestSuite
## Intégration des boss scriptés dans l'arène (GDD Boss scriptés) : entrée en scène, attaques, phases, fin du combat.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")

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
