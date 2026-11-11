extends GdUnitTestSuite
## Story hud-004 (GDD HUD de combat R3, CA-09) : barre d'un Rouillard jamais touché cachée, visible après un coup ;
## un Élite a toujours sa barre.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const M := preload("res://src/ui/combat_hud_model.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(7)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func test_untouched_rouillard_has_no_bar_until_hit() -> void:
	# Arrange
	var e: Node3D = arena.spawn("rouillard", Vector3(0, 0, -6.0))
	await arena.ticks(1)
	var bar: Node3D = e.get("health_bar")
	assert_bool(bar.visible).is_false()
	# Act
	Combat.hit(e, 1.0, Vector3(0, 0, 0), 0.0, {"team": "hero", "tag": "combo"})
	await arena.ticks(1)
	# Assert
	assert_bool(bar.visible).is_true()


func test_elite_always_shows_its_bar() -> void:
	# Arrange / Act
	var e: Node3D = arena.spawn("rouillard", Vector3(0, 0, -6.0), true, "incendiaire")
	await arena.ticks(1)
	# Assert
	assert_bool((e.get("health_bar") as Node3D).visible).is_true()


## Règle pure, tous les cas (y compris le mode "always" et la mort).
func test_enemy_bar_visibility_rule() -> void:
	assert_bool(M.enemy_bar_visible(1.0, false, false, "after_hit")).is_false()
	assert_bool(M.enemy_bar_visible(0.9, true, false, "after_hit")).is_true()
	assert_bool(M.enemy_bar_visible(1.0, true, false, "after_hit")).is_true()
	assert_bool(M.enemy_bar_visible(1.0, false, true, "after_hit")).is_true()
	assert_bool(M.enemy_bar_visible(1.0, false, false, "always")).is_true()
	assert_bool(M.enemy_bar_visible(0.0, true, true, "always")).is_false()
