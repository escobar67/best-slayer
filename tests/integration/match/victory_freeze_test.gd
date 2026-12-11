extends GdUnitTestSuite
## Fin de partie : le combat s'arrête net (retour de Juan David du 2026-12-10 : à la victoire, les ennemis restants
## frappaient encore le héros derrière l'écran de fin). Couvre `MatchServer._freeze_combat` et `Combat.halted`.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node3D
var server: Node


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(11)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	server = MatchServerScript.new()
	server.name = "Match"   # pas « MatchServer » : les ennemis visent alors le héros factice du groupe « player »
	server.set("practice", true)   # ni profil ni statistiques écrits par la fin de partie
	server.set_physics_process(false)   # horloge de partie inutile ici
	arena.add_child(server)
	await arena.ticks(2)


func after_test() -> void:
	Combat.halt_for(null)
	Rng.authority_override = -1
	Rng.end_match()


func test_enemy_next_to_hero_deals_no_hit_after_victory() -> void:
	# Arrange : un Faucheur à 2,5 m, prêt à bondir
	var e: Node3D = arena.spawn("faucheur", Vector3(0, 0, -2.5))
	await arena.ticks(2)
	# Act
	server.call("win")
	await arena.ticks(180)
	# Assert : aucun coup reçu, l'ennemi n'est plus traité
	assert_int(arena.hero.hits.size()).is_equal(0)
	assert_int(e.process_mode).is_equal(Node.PROCESS_MODE_DISABLED)
	assert_int(arena.hero.process_mode).is_equal(Node.PROCESS_MODE_DISABLED)


func test_combat_refuses_hits_once_match_is_over() -> void:
	# Arrange
	assert_bool(Combat.halted()).is_false()
	assert_int(Combat.hit(arena.hero, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_equal(10)
	# Act
	server.call("lose", "test")
	# Assert
	assert_bool(Combat.halted()).is_true()
	assert_int(Combat.hit(arena.hero, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_equal(0)


func test_freed_match_no_longer_halts_combat() -> void:
	server.call("win")
	assert_bool(Combat.halted()).is_true()
	server.free()
	assert_bool(Combat.halted()).is_false()
	assert_int(Combat.hit(arena.hero, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_greater(0)


func test_enemy_keeps_attacking_while_match_runs() -> void:
	# Témoin : sans fin de partie, le même Faucheur touche bien le héros
	arena.spawn("faucheur", Vector3(0, 0, -2.5))
	for i in 180:
		await arena.ticks(1)
		if arena.hero.hits.size() > 0:
			break
	assert_int(arena.hero.hits.size()).is_greater(0)
