extends GdUnitTestSuite
## Ciblage des boss en coop dans l'arène réelle (décision de Juan David du 2026-11-22, GDD Multijoueur PVE B4, GDD IA
## ennemie F1) : la cible ne change pas de la préparation à la fin d'une attaque (`bosses.json > targeting.lock_states`,
## lu par `enemy_base.gd`, sans toucher au code des boss) ; ensuite le boss passe au héros qui lui inflige le plus de
## dégâts.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const EnemyBase := preload("res://src/gameplay/enemies/enemy_base.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")

const HIT := 100.0
const MAX_WAIT_FRAMES := 900

var fixture: RefCounted
var arena: Node
var server: Node
var wm: Node3D


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start_two_heroes() -> void:
	fixture.call("begin", Fixture.party(1, 1, false), "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	wm = arena.get_node("WaveManager") as Node3D


func _lock_values(boss: Node) -> Array:
	return EnemyBase.state_values(boss.get_script(), GameData.get_domain("bosses")["targeting"]["lock_states"])


## Préparation et attaque : la cible reste celle du début, même si l'autre héros frappe fort ; après l'attaque, le
## boss passe à ce héros (auteur de tous les dégâts récents).
func test_boss_keeps_its_target_during_an_attack_then_turns_to_the_top_damage_dealer() -> void:
	# Arrange
	await _start_two_heroes()
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	var heroes: Array = server.call("heroes")
	var near := heroes[0] as Node3D
	var far := heroes[1] as Node3D
	near.global_position = boss.global_position + Vector3(3.0, 0.0, 0.0)
	far.global_position = boss.global_position + Vector3(-8.0, 0.0, 0.0)
	var lock := _lock_values(boss)
	assert_array(lock).is_not_empty()
	# Le délai de l'hystérésis est écoulé : sans verrou, le boss pourrait changer de cible à tout moment
	var cooldown := float(GameData.get_domain("bosses")["targeting"]["switch_cooldown"])
	for i in roundi((cooldown + 1.0) * 60.0):
		await get_tree().physics_frame
	var frames := 0
	while lock.has(int(boss.get("state"))) and frames < MAX_WAIT_FRAMES:
		await get_tree().physics_frame
		frames += 1
	frames = 0
	while not lock.has(int(boss.get("state"))) and frames < MAX_WAIT_FRAMES:
		await get_tree().physics_frame
		frames += 1
	assert_bool(lock.has(int(boss.get("state")))).override_failure_message("le boss n'a pas attaqué").is_true()
	var locked_on: Node3D = boss.get("_player")
	var other: Node3D = far if locked_on == near else near
	# Act / Assert : pendant toute l'attaque, l'autre héros frappe et la cible ne bouge pas
	frames = 0
	while lock.has(int(boss.get("state"))) and frames < MAX_WAIT_FRAMES:
		if frames % 6 == 0:
			Combat.hit(boss, HIT, other.global_position, 0.0, {"source": other})
		await get_tree().physics_frame
		frames += 1
		if lock.has(int(boss.get("state"))) and is_instance_valid(locked_on) and not bool(locked_on.get("_dead")):
			assert_object(boss.get("_player")).override_failure_message("cible changée pendant l'attaque (image %d)" % frames).is_same(locked_on)
	# Après l'attaque : il passe à celui qui frappe (délai de l'hystérésis compris)
	frames = 0
	while boss.get("_player") != other and frames < MAX_WAIT_FRAMES:
		if frames % 6 == 0:
			Combat.hit(boss, HIT, other.global_position, 0.0, {"source": other})
		await get_tree().physics_frame
		frames += 1
	assert_object(boss.get("_player")).is_same(other)
