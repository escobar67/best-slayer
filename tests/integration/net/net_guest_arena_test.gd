extends GdUnitTestSuite
## Plan multijoueur E10a : la vraie arène chargée sur un poste SANS autorité (invité réseau, `Rng.authority_override = 0`)
## construit les héros de la partie en RÉPLIQUE et ne démarre rien : pas de vague, pas d'ennemi, aucun tirage de hasard
## de gameplay (donc aucune erreur de `Rng.stream`), pendant plus que la préparation (5 s). Le héros local de l'invité
## produit une trame par tick pour l'hôte ; ses PV viennent de l'hôte.
## Durée : ≈ 6 s réelles (la préparation doit être dépassée).

const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

var fixture: RefCounted
var arena: Node
var catcher: CoopFixture.ErrorCatcher


func before_test() -> void:
	fixture = CoopFixture.new()
	# Ce poste est le joueur 2 ; les joueurs 1 et 3 sont pilotés par le réseau (jamais des bots locaux chez l'invité)
	fixture.call("begin", [{"slot": 1, "hero_id": "breche", "is_local": false, "bot": false},
		{"slot": 2, "hero_id": "fantassin", "is_local": true, "bot": false},
		{"slot": 3, "hero_id": "severe", "is_local": false, "bot": false}], "coop")
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	Rng.begin_match(CoopFixture.SEED)
	Rng.authority_override = 0


func after_test() -> void:
	Rng.authority_override = -1
	OS.remove_logger(catcher)
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


## Charge l'arène et attend que ses 3 héros soient des répliques (au plus 1 s) ; renvoie les héros de l'arène.
func _load_guest_arena() -> Array:
	arena = (load(CoopFixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	var in_arena := func() -> Array:
		return get_tree().get_nodes_in_group("player").filter(func(h: Node) -> bool: return arena.is_ancestor_of(h))
	for i in 60:
		var list: Array = in_arena.call()
		if list.size() == 3 and list.all(func(h: Node) -> bool: return bool(h.get("replica"))):
			break
		await get_tree().physics_frame
	await get_tree().physics_frame
	return in_arena.call()


func test_guest_arena_builds_replicas_and_starts_nothing() -> void:
	# Arrange
	var heroes: Array = await _load_guest_arena()
	var waves := arena.get_node("WaveManager")
	var server := arena.get_node("MatchServer")
	var local := arena.get_node("Player")
	var frames: Array = []
	local.connect("replica_frame", func(f: RefCounted) -> void: frames.append(f))
	var start := {}
	for h: Node3D in heroes:
		start[h] = h.global_position
	# Act : plus que la préparation, qui lancerait la première vague chez l'hôte
	var prep := float(GameData.get_domain("arena_waves").get("prep_time", 5.0))
	for i in int((prep + 0.8) * 60.0):
		await get_tree().physics_frame
	# Assert : trois répliques, rien de démarré, aucun ennemi, aucune erreur
	assert_bool(bool(waves.get("_replica"))).is_true()
	assert_int(heroes.size()).is_equal(3)
	for h: Node3D in heroes:
		assert_bool(bool(h.get("replica"))).is_true()
		assert_vector(h.global_position).is_equal(start[h])   # rien ne bouge sans l'hôte
	assert_int(int(local.get("slot"))).is_equal(2)
	assert_int(int(server.get("kills"))).is_equal(0)
	assert_int(int(waves.get("current_wave"))).is_equal(0)
	assert_str(str(server.get("team_mode"))).is_equal("coop")
	assert_bool(get_tree().get_nodes_in_group("enemy").any(func(e: Node) -> bool: return arena.is_ancestor_of(e))).is_false()
	assert_int(frames.size()).is_greater_equal(int(prep * 60.0))
	assert_array(catcher.errors).is_empty()


func test_replica_takes_health_from_the_host_only() -> void:
	# Arrange
	await _load_guest_arena()
	var hero := arena.get_node("Player")
	var seen: Array = []
	hero.connect("health_changed", func(cur: float, mx: float) -> void: seen.append([cur, mx]))
	# Act
	hero.call("apply_replica_state", 37.0, 140.0, false)
	hero.call("apply_replica_state", 0.0, 140.0, true)
	# Assert
	assert_array(seen).is_equal([[37.0, 140.0], [0.0, 140.0]])
	assert_bool(bool(hero.get("_dead"))).is_true()
	assert_array(catcher.errors).is_empty()


## ADR-0015 §10 (relecture du 2026-11-22) : le héros d'un joueur coupé est invulnérable pendant le délai de grâce.
func test_absent_player_hero_is_invulnerable() -> void:
	# Arrange
	await _load_guest_arena()
	var hero := arena.get_node("Player")
	var before := bool(hero.call("is_invulnerable"))
	# Act
	hero.set("net_absent", true)
	# Assert
	assert_bool(before).is_false()
	assert_bool(bool(hero.call("is_invulnerable"))).is_true()
