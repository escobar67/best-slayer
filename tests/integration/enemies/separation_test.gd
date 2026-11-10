extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-13 (R6) — 20 Rouillards autour d'un héros ne se superposent pas. Story ia-006.

const Rng := preload("res://src/core/rng.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const Separation := preload("res://src/gameplay/enemies/separation.gd")
const GameData := preload("res://src/core/game_data.gd")

## Apparition (0,3 s = 18 ticks) + 1 s de poursuite
const TICKS := 18 + 60
const TOLERANCE := 0.1

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(13)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func test_twenty_rouillards_keep_min_center_distance_after_one_second() -> void:
	var min_dist := float(GameData.load_json("res://assets/data/enemies.json")["ai"]["separation_distance"])
	var enemies: Array[Node3D] = []
	for i in 20:
		var r := 3.0 if i < 10 else 5.0
		var a := TAU * float(i % 10) / 10.0 + (0.31 if i >= 10 else 0.0)
		enemies.append(arena.spawn("rouillard", Vector3(cos(a) * r, 0.0, sin(a) * r)))
	await arena.ticks(TICKS)
	var pts := PackedVector3Array()
	for e in enemies:
		pts.append(e.global_position)
	assert_float(Separation.min_pair_distance(pts)).is_greater_equal(min_dist - TOLERANCE)
