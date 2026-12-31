extends GdUnitTestSuite
## Éclats d'XP (2026-12-31) : petits, au ras du sol, et cachés tant que le corps tombe.

const XpGem := preload("res://src/gameplay/progression/xp_gem.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_a_shard_waits_for_the_body_then_grows_to_full_size() -> void:
	assert_float(XpGem.reveal(0.0, 0.9, 0.35)).is_equal(0.0)
	assert_float(XpGem.reveal(0.9, 0.9, 0.35)).is_equal(0.0)
	assert_float(XpGem.reveal(1.15, 0.9, 0.35)).is_between(0.6, 1.2)
	assert_float(XpGem.reveal(1.25, 0.9, 0.35)).is_equal_approx(1.0, 0.001)
	assert_float(XpGem.reveal(9.0, 0.9, 0.35)).is_equal_approx(1.0, 0.001)


## Un éclat reste sous la hauteur d'un corps couché, même pour un ennemi qui vaut beaucoup.
func test_a_shard_never_hides_a_body() -> void:
	var look: Dictionary = GameData.get_domain("feedback").get("xp_gem", {})
	assert_float(2.0 * 0.62 * float(look["size_max_m"])).is_less(0.35)
	assert_float(float(look["reveal_delay_s"])).is_between(0.4, 1.5)


## En fin de vague, le directeur attire toute l'XP restante en écrivant `magnetized` : elle doit s'allumer aussi.
func test_xp_pulled_at_the_end_of_a_wave_lights_up() -> void:
	var gem := auto_free(XpGem.new()) as Node3D
	add_child(gem)
	var mesh := gem.get("_mesh") as MeshInstance3D
	assert_float(float((mesh.material_override as ShaderMaterial).get_shader_parameter("lit"))).is_equal(0.0)
	gem.set("magnetized", true)
	gem.call("_show_shard")
	assert_float(float((mesh.material_override as ShaderMaterial).get_shader_parameter("lit"))).is_equal(1.0)
	assert_float(mesh.scale.x).is_greater(0.1)
