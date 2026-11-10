extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-14 (R11, ADR-0012) — coût moyen de l'IA avec 60 ennemis vivants sur 600 ticks.
## Seuil : 2 ms par tick (GDD). Mesure faite sur la machine qui lance les tests ; la « machine cible » du GDD reste à
## confirmer à part. Story ia-006.

const Rng := preload("res://src/core/rng.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const EnemyBase := preload("res://src/gameplay/enemies/enemy_base.gd")

const ENEMIES := 60
const TICKS := 600
const WINDOWS := 6
const BUDGET_MS := 2.0
## Pas de Pétard : ses explosions (qui touchent les ennemis) videraient l'arène et la mesure ne porterait plus sur
## 60 ennemis vivants ; son IA (poursuite + mèche) coûte comme celle du Rouillard.
const TYPES := ["rouillard", "rouillard", "rouillard", "cracheur", "bastion", "cracheur"]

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
		arena.spawn(type_id, Vector3(cos(a) * r, 0.0, sin(a) * r))
	await arena.ticks(20)
	# 6 fenêtres de 100 ticks : on retient la médiane des moyennes par fenêtre, pour qu'un pic de charge de la machine
	# (autre processus) ne fasse pas passer le coût de l'IA pour un dépassement. La moyenne globale est aussi consignée.
	var windows: Array[float] = []
	var total := 0
	EnemyBase.profile_ai = true
	for w in WINDOWS:
		EnemyBase.profile_usec = 0
		await arena.ticks(TICKS / WINDOWS)
		total += EnemyBase.profile_usec
		windows.append(float(EnemyBase.profile_usec) / 1000.0 / float(TICKS / WINDOWS))
	EnemyBase.profile_ai = false
	var alive := get_tree().get_nodes_in_group("enemy").size()
	assert_int(alive).is_equal(ENEMIES)
	windows.sort()
	var median_ms := (windows[WINDOWS / 2 - 1] + windows[WINDOWS / 2]) * 0.5
	var mean_ms := float(total) / 1000.0 / float(TICKS)
	print("CA-14 : %d ennemis au départ (%d vivants à la fin), %d ticks : IA médiane %.3f ms/tick, moyenne %.3f (seuil %.1f ms)"
			% [ENEMIES, alive, TICKS, median_ms, mean_ms, BUDGET_MS])
	assert_float(median_ms).is_less(BUDGET_MS)
