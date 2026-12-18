extends GdUnitTestSuite
## Cadeau empoisonné, rendu (juge visuel 2026-12-16 : « cadeau = petit cube », « crâne en sphère lisse », primitives
## noires sans matière). Le coffre est en fer PBR du mobilier, le crâne a des orbites, un nez, des dents et une
## mâchoire, l'os n'est jamais blanc pur.

const PoisonedGift := preload("res://src/gameplay/pvp/poisoned_gift.gd")
const GameData := preload("res://src/core/game_data.gd")


func before() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()


func _gift() -> Area3D:
	var g: Area3D = auto_free(PoisonedGift.new())
	g.set("ribbon", Color("#E8A25A"))
	add_child(g)
	return g


func test_skull_is_modelled_not_a_smooth_ball() -> void:
	var g := _gift()
	var skull := g.find_child("Crane", true, false) as Node3D
	assert_object(skull).is_not_null()
	if skull == null:
		return
	# boîte crânienne, arcades, pommettes, orbites, nez, maxillaire, dents, mandibule
	assert_int(skull.get_child_count()).is_greater_equal(10)
	var bone := (skull.get_child(0) as MeshInstance3D).material_override as StandardMaterial3D
	assert_float(bone.albedo_color.v).is_less(0.8)


func test_chest_wears_the_arena_iron_and_is_not_a_small_cube() -> void:
	var g := _gift()
	var body := g.find_child("Coffre", true, false) as Node3D
	assert_object(body).is_not_null()
	if body == null:
		return
	assert_float(body.scale.x).is_greater_equal(1.2)
	var textured := 0
	for c in body.get_children():
		if c is MeshInstance3D and (c as MeshInstance3D).material_override is ShaderMaterial:
			if ((c as MeshInstance3D).material_override as ShaderMaterial).get_shader_parameter("albedo_tex") != null:
				textured += 1
	assert_int(textured).is_greater_equal(2)
