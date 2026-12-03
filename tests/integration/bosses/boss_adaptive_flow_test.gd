extends GdUnitTestSuite
## Boss adaptatifs dans l'arène (GDD Boss adaptatifs n° 13 : R1, R3, R6, R7 ; CA-04, CA-05).
## Les vraies esquives du héros sont comptées ; le Contremaître pousse la chaîne contre un joueur qui esquive à gauche.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var wm: Node
var observer: Node
var player: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	observer = wm.get("boss_observer")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _spawn_contremaitre() -> Node3D:
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	await get_tree().physics_frame
	return boss


func _left_dodges(n: int) -> void:
	for i in n:
		observer.call("record", 1, Vector2(-1.0, 0.0))


func test_observer_is_created_in_the_arena() -> void:
	# Assert
	assert_object(observer).is_not_null()
	assert_object(arena.get_node_or_null("BossObserver")).is_same(observer)


## R1 : un vrai dash du héros, direction tenue à gauche, est compté pour son emplacement.
func test_hero_dash_is_counted_with_its_held_direction() -> void:
	# Arrange : le héros tient la gauche dans sa dernière trame d'entrées
	await get_tree().physics_frame
	var frame: RefCounted = player.get("last_frame")
	frame.set("move", Vector2(-1.0, 0.0))
	# Act
	player.emit_signal("dashed", Vector3.LEFT)
	# Assert
	var counts: Dictionary = (observer.get("model") as RefCounted).get("counts")
	assert_float(float((counts.get(1, {}) as Dictionary).get("dodge_left", 0.0))).is_equal(1.0)


## R3 / F3 : après 15 esquives à gauche, le Contremaître multiplie le poids de la chaîne, et elle seule.
func test_contremaitre_weights_its_chain_against_a_left_dodger() -> void:
	# Arrange
	_left_dodges(15)
	# Act
	var boss := await _spawn_contremaitre()
	var mults: Dictionary = boss.call("adaptive_mults")
	# Assert
	assert_dict(mults).contains_keys(["chain"])
	assert_float(float(mults["chain"])).is_equal_approx(2.0, 0.0001)
	assert_int(mults.size()).is_equal(1)


## CA-02 en jeu : sans assez d'esquives, le boss reste scripté pur.
func test_boss_stays_scripted_without_enough_dodges() -> void:
	# Arrange
	_left_dodges(5)
	# Act
	var boss := await _spawn_contremaitre()
	# Assert
	assert_dict(boss.call("adaptive_mults") as Dictionary).is_empty()


## CA-04 / R7 : l'adaptation ne change ni les PV, ni les dégâts, ni le télégraphe des attaques contrées.
func test_adaptation_never_changes_health_damage_or_telegraph() -> void:
	# Arrange : un joueur très prévisible (poids de la chaîne ×2)
	_left_dodges(20)
	var data: Dictionary = GameData.get_domain("bosses")["contremaitre"]
	# Act
	var boss := await _spawn_contremaitre()
	boss.call("_begin_attack", "chain")
	# Assert
	assert_float(float(boss.get("max_health"))).is_equal_approx(
			float(data["health"]) * float(boss.get("health_multiplier")), 0.01)
	assert_float(float(boss.get("damage_scale"))).is_equal(1.0)
	assert_float(float(boss.get("_windup"))).is_equal_approx(float((data["attacks"] as Dictionary)["chain"]["windup"]), 0.02)


## CA-05 / R6 : le premier contre appliqué est annoncé une seule fois, avec la réplique des données.
func test_counter_is_announced_once() -> void:
	# Arrange
	_left_dodges(15)
	var boss := await _spawn_contremaitre()
	var lines: Array = []
	observer.connect("habit_announced", func(slot: int, habit: String, _name: String, line: String) -> void:
		lines.append([slot, habit, line]))
	# Act
	boss.call("_announce_counter", "chain")
	boss.call("_announce_counter", "chain")
	boss.call("_announce_counter", "hook")
	# Assert
	var expected := str(((GameData.get_domain("bosses")["adaptive"] as Dictionary)["lines"] as Dictionary)["dodge_left"])
	assert_array(lines).contains_exactly([[1, "dodge_left", expected]])


## Suspension : les compteurs passent par la sauvegarde de partie du directeur de vagues.
func test_observer_counts_survive_snapshot_and_restore() -> void:
	# Arrange
	_left_dodges(13)
	var saved: Dictionary = observer.call("snapshot")
	observer.call("restore", {})
	# Act
	observer.call("restore", saved)
	# Assert
	assert_float(float((observer.get("model") as RefCounted).call("total", 1))).is_equal(13.0)
