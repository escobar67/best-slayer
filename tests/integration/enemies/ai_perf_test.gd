extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-14 (R11, ADR-0012) — coût moyen de l'IA avec 60 ennemis vivants sur 600 ticks.
## Seuil : 2 ms par tick (GDD). Mesure faite sur la machine qui lance les tests ; la « machine cible » du GDD reste à
## confirmer à part. Story ia-006.

const Rng := preload("res://src/core/rng.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const EnemyBase := preload("res://src/gameplay/enemies/enemy_base.gd")

const ENEMIES := 60
const TICKS := 600
const BUDGET_MS := 2.0
const TYPES := ["rouillard", "rouillard", "rouillard", "cracheur", "bastion", "petard"]

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(60)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	EnemyBase.profile_ai = false
	Rng.authority_override = -1
	Rng.end_match()


func test_sixty_enemies_ai_mean_cost_under_budget() -> void:
	for i in ENEMIES:
		var a := TAU * float(i) / float(ENEMIES)
		var r := 8.0 + float(i % 4) * 4.0
		var type_id: String = TYPES[i % TYPES.size()]
		# Pétards et Rouillards loin du héros factice : on mesure la poursuite, pas une arène vidée par les explosions
		arena.spawn(type_id, Vector3(cos(a) * r, 0.0, sin(a) * r))
	await arena.ticks(20)
	EnemyBase.profile_usec = 0
	EnemyBase.profile_ai = true
	await arena.ticks(TICKS)
	EnemyBase.profile_ai = false
	var mean_ms := float(EnemyBase.profile_usec) / 1000.0 / float(TICKS)
	print("CA-14 : %d ennemis au départ, %d ticks, IA moyenne = %.3f ms/tick (seuil %.1f ms)" % [ENEMIES, TICKS, mean_ms, BUDGET_MS])
	assert_float(mean_ms).is_less(BUDGET_MS)
