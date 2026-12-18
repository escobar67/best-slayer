extends GdUnitTestSuite
## Malédictions du Débordement qui se voient (lot 4, 2026-12-16) : Chair lourde = vraies chaînes (maillons en volume),
## lingots traînés et joug ; Brouillard = bancs de brume autour du joueur, qui se défont à la fin. Aucun tore, aucun
## disque à plat au sol.

const HeavyCurseFx := preload("res://src/vfx/heavy_curse_fx.gd")
const FogCurseFx := preload("res://src/vfx/fog_curse_fx.gd")
const GameData := preload("res://src/core/game_data.gd")


func before() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()


func _look(kind: String) -> Dictionary:
	var deb: Dictionary = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	return ((deb.get("curses", {}) as Dictionary).get(kind, {}) as Dictionary).get("look", {})


func test_heavy_flesh_drags_real_chains_ingots_and_a_yoke() -> void:
	var look := _look("curse_heavy")
	assert_dict(look).is_not_empty()
	var fx: Node3D = auto_free(HeavyCurseFx.new())
	fx.set("cfg", look)
	add_child(fx)
	var links: Array = fx.get("links")
	var ingots: Array = fx.get("ingots")
	assert_int(links.size()).is_greater_equal(2 * int(look["links"]))
	assert_int(ingots.size()).is_equal(2)
	assert_object(fx.get_node_or_null("Joug")).is_not_null()
	# un maillon est une boucle en volume (trou au centre), pas une capsule : plus de sommets qu'un pavé, épaisseur réelle
	var mesh := (links[0] as MeshInstance3D).mesh
	var aabb := mesh.get_aabb()
	assert_float(aabb.size.y).is_equal_approx(float(look["link_m"]), 0.02)
	assert_float(aabb.size.z).is_greater(0.02)
	assert_int(mesh.get_faces().size() / 3).is_greater(60)
	# lisible de la caméra de jeu : lingot d'au moins 40 cm, traîné à plus d'un mètre derrière le héros
	var ingot := ingots[0] as MeshInstance3D
	assert_float(ingot.mesh.get_aabb().size.x).is_greater_equal(0.4)
	assert_float(ingot.position.z).is_greater_equal(1.0)
	# matière texturée, pas un aplat
	assert_object((ingot.material_override as ShaderMaterial).get_shader_parameter("albedo_tex")).is_not_null()


func test_fog_curse_rolls_banks_of_mist_then_dissipates() -> void:
	var look := _look("curse_fog")
	assert_dict(look).is_not_empty()
	var hero: Node3D = auto_free(Node3D.new())
	add_child(hero)
	hero.global_position = Vector3(-12.0, 0.0, 4.0)
	var fog: Node3D = FogCurseFx.new()
	fog.set("cfg", look)
	fog.set("target", hero)
	add_child(fog)
	assert_int(int(fog.call("wisp_count"))).is_greater_equal(100)
	assert_bool(fog.is_in_group("pvp_fog_fx")).is_true()
	await get_tree().process_frame
	assert_float(fog.global_position.x).is_equal_approx(-12.0, 0.01)
	fog.call("dissipate")
	assert_bool(bool(fog.get("leaving"))).is_true()
	assert_bool(fog.is_in_group("pvp_fog_fx")).is_false()
	for ps: Node in fog.get_children():
		assert_bool((ps as CPUParticles3D).emitting).is_false()
	fog.queue_free()
