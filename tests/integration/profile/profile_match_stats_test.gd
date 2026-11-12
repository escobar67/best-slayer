extends GdUnitTestSuite
## Intégration : MatchServer cumule les dégâts infligés par les héros et les transmet au profil en fin de
## partie (GDD Profil & sauvegarde F3 — « damage_dealt cumulé »).
## Story : production/epics/profil-et-sauvegarde/story-002-statistiques-historique-abandon.md

const Arena := preload("res://src/levels/arena/arena.tscn")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")

var arena: Node3D
var server: Node
var director: Node3D
var hero: Node3D


func before_test() -> void:
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	director = arena.get_node("WaveManager")
	hero = arena.get_node("Player")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func _spawn_target() -> Node3D:
	director.current_wave = 1
	director._enter(director.Phase.WAVE)
	director._spawn_enemy({"type": "tank", "elite": false, "affix": ""}, Vector3(10, 0, 10))
	return director.get_child(director.get_child_count() - 1) as Node3D


func test_hero_hits_are_summed_and_enemy_hits_are_not() -> void:
	var enemy := _spawn_target()
	var dealt := Combat.hit(enemy, 7.0, hero.global_position, 0.0, {"team": "hero", "source": hero})
	dealt += Combat.hit(enemy, 5.0, hero.global_position, 0.0, {"team": "hero", "source": hero})
	Combat.hit(hero, 3.0, enemy.global_position, 0.0, {"team": "enemy", "source": enemy})
	assert_int(dealt).is_greater(0)
	assert_int(server.damage_dealt).is_equal(dealt)


func test_abandon_writes_match_damage_to_history() -> void:
	var enemy := _spawn_target()
	var dealt := Combat.hit(enemy, 9.0, hero.global_position, 0.0, {"team": "hero", "source": hero})
	server.abandon()
	var h: Dictionary = (ProfileService.profile["history"] as Array)[0]
	assert_int(int(h["damage_dealt"])).is_equal(dealt)
	assert_int(int(h["seed"])).is_equal(server.master_seed)
	assert_str(str(h["result"])).is_equal("abandoned")
