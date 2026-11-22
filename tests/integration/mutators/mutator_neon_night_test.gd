extends GdUnitTestSuite
## Story mutateurs-de-partie/story-004 — Nuit Néon : ambiance assombrie avec plancher de visibilité,
## ennemis porteurs d'une lueur (GDD Mutateurs de partie R3, Visual/Audio Requirements).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const NeonNight := preload("res://src/levels/arena/neon_night.gd")
const ArenaLook := preload("res://src/levels/arena/arena_look.gd")

var arena: Node
var waves: Node


func _open(mutators: String) -> void:
	MatchSettings.mutators = mutators
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	await get_tree().process_frame
	waves = arena.get_node("WaveManager")


## Ambiance de jour attendue sans mutateur : celle du rendu choisi dans les options (« Peint » par défaut depuis le
## 2026-11-22, « Classique » = ArenaLook.AMBIENT_ENERGY).
func _day_ambient() -> float:
	if int(arena.get_node("ArenaLook").get("look")) == 0:
		return ArenaLook.AMBIENT_ENERGY
	return float(GameData.get_domain("arena_layout")["lighting_peint"]["ambient_energy"])


func after_test() -> void:
	MatchSettings.mutators = "off"
	Rng.authority_override = -1
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _env() -> Environment:
	return (arena.get_node("WorldEnvironment") as WorldEnvironment).environment


func test_darkened_never_goes_below_floor_nor_above_base() -> void:
	assert_float(NeonNight.darkened(0.45, 0.6, 0.15)).is_equal_approx(0.27, 0.0001)
	assert_float(NeonNight.darkened(0.45, 0.1, 0.15)).is_equal(0.15)
	assert_float(NeonNight.darkened(0.1, 0.5, 0.15)).is_equal(0.1)


func test_arena_keeps_daylight_without_the_mutator() -> void:
	await _open("off")
	assert_bool(arena.get_node("ArenaLook/NeonNight").get("active")).is_false()
	assert_float(_env().ambient_light_energy).is_equal_approx(_day_ambient(), 0.001)


func test_neon_night_darkens_arena_above_visibility_floor() -> void:
	await _open("nuit_neon")
	var cfg: Dictionary = GameData.get_domain("mutators")["neon_night"]
	assert_bool(arena.get_node("ArenaLook/NeonNight").get("active")).is_true()
	assert_float(_env().ambient_light_energy).is_less(_day_ambient())
	assert_float(_env().ambient_light_energy).is_greater_equal(float(cfg["visibility_floor"]))
	assert_float((arena.get_node("Sun") as DirectionalLight3D).light_energy).is_less(0.75)


func test_enemies_carry_a_glow_in_neon_night() -> void:
	await _open("nuit_neon")
	waves.call("_spawn_enemy", {"type": "tireur", "elite": false, "affix": ""}, Vector3(12.0, 0.0, 12.0))
	await get_tree().process_frame
	await get_tree().process_frame
	var enemy := get_tree().get_nodes_in_group("enemy")[0] as Node3D
	var light := enemy.get_node_or_null("NeonNightGlow") as OmniLight3D
	assert_object(light).is_not_null()
	assert_float(light.light_color.g).is_greater(light.light_color.r)   # tireur : vert acide
	assert_float(light.light_energy).is_greater(0.0)


func test_enemies_have_no_glow_without_the_mutator() -> void:
	await _open("off")
	waves.call("_spawn_enemy", {"type": "tireur", "elite": false, "affix": ""}, Vector3(12.0, 0.0, 12.0))
	await get_tree().process_frame
	var enemy := get_tree().get_nodes_in_group("enemy")[0] as Node3D
	assert_object(enemy.get_node_or_null("NeonNightGlow")).is_null()
