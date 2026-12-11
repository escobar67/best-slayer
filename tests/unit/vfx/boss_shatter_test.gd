# Mort en éclats de l'Astrarique (2026-12-10, demande de Juan David : « exploser en mille morceaux, type Faille, pas de
# feu ») : src/vfx/boss_shatter.gd et bosses.json > astrarique > model > shatter.
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const BossShatter := preload("res://src/vfx/boss_shatter.gd")

const GRAVITY := 16.0
const DT := 1.0 / 60.0


func _shatter_cfg() -> Dictionary:
	return (GameData.get_domain("bosses")["astrarique"]["model"] as Dictionary).get("shatter", {})


func test_a_piece_flies_up_and_away_from_the_core() -> void:
	var v := BossShatter.launch_velocity(Vector3(1.0, 0.2, 0.0), 7, [3.0, 7.0], [3.0, 7.5])
	assert_float(v.y).is_greater_equal(3.0)
	assert_float(Vector2(v.x, v.z).length()).is_between(3.0, 7.0)
	# Vers l'extérieur : jamais revenu vers le cœur (écart de direction borné à ±26°)
	assert_float(Vector3(v.x, 0.0, v.z).normalized().dot(Vector3.RIGHT)).is_greater(0.85)


func test_a_piece_right_above_the_core_still_leaves_sideways() -> void:
	var v := BossShatter.launch_velocity(Vector3(0.0, 0.5, 0.0), 3, [3.0, 7.0], [3.0, 7.5])
	assert_float(Vector2(v.x, v.z).length()).is_greater_equal(3.0)


func test_the_same_bone_always_leaves_the_same_way() -> void:
	var a := BossShatter.launch_velocity(Vector3(0.3, 0.0, -0.4), 12, [3.0, 7.0], [3.0, 7.5])
	var b := BossShatter.launch_velocity(Vector3(0.3, 0.0, -0.4), 12, [3.0, 7.0], [3.0, 7.5])
	assert_vector(a).is_equal(b)


func test_a_falling_piece_lands_bounces_and_comes_to_rest_on_the_ground() -> void:
	var s := {"pos": Vector3(0.0, 3.0, 0.0), "vel": Vector3(4.0, 5.0, 0.0), "rest": false}
	var hits := 0
	for i in 600:
		if BossShatter.step(s, DT, GRAVITY, 0.25, 0.32, 0.55):
			hits += 1
	assert_bool(s["rest"]).is_true()
	assert_int(hits).is_greater_equal(1)
	assert_float((s["pos"] as Vector3).y).is_equal_approx(0.25, 0.001)
	# Le frottement l'arrête près du point de chute, pas au bout de l'arène
	assert_float((s["pos"] as Vector3).x).is_less(12.0)


func test_a_resting_piece_no_longer_moves() -> void:
	var s := {"pos": Vector3(1.0, 0.25, 2.0), "vel": Vector3.ZERO, "rest": true}
	assert_bool(BossShatter.step(s, DT, GRAVITY, 0.25, 0.32, 0.55)).is_false()
	assert_vector(s["pos"]).is_equal(Vector3(1.0, 0.25, 2.0))


func test_each_bone_joins_the_piece_of_its_closest_listed_ancestor() -> void:
	# root(0) <- hover(1) <- arm(2) <- plate(3) ; hover <- core(4) <- petal(5)
	var parents := PackedInt32Array([-1, 0, 1, 2, 1, 4])
	var groups := BossShatter.groups_of(parents, [2, 5])
	assert_array(Array(groups)).is_equal([0, 0, 1, 1, 0, 2])   # la plaque suit son bras, le reste est le corps


func test_a_triangle_follows_the_attachment_of_most_of_its_corners() -> void:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3.ZERO, Vector3.RIGHT, Vector3.UP, Vector3.BACK])
	arrays[Mesh.ARRAY_INDEX] = PackedInt32Array([0, 1, 2, 1, 2, 3])
	# Une seule attache par sommet : 0, 1, 1, 1
	arrays[Mesh.ARRAY_BONES] = PackedInt32Array([0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0])
	arrays[Mesh.ARRAY_WEIGHTS] = PackedFloat32Array([1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0])
	var out := BossShatter.split_surface(arrays, PackedInt32Array([0, 3]), [Transform3D.IDENTITY, Transform3D.IDENTITY])
	# Les deux triangles ont au moins deux sommets sur l'attache 1 : tout part dans le morceau 3, rien dans le corps
	assert_bool(out.has(0)).is_false()
	assert_int((out[3]["order"] as Array).size()).is_equal(6)


func test_the_astrarique_shatters_in_rift_violet_without_fire() -> void:
	var c := _shatter_cfg()
	assert_bool(c.is_empty()).is_false()
	assert_str(str(c["color"])).is_equal("#A45CFF")   # violet de la Faille (bible artistique)
	var fx := str(c["fx"])
	var effects: Dictionary = GameData.get_domain("feedback")["flipbooks"]["effects"]
	assert_bool(effects.has(fx)).is_true()
	for layer: Dictionary in effects[fx]:
		assert_bool(str(layer["sheet"]) in ["fire_burst", "flame_lick", "flame_tongue", "ember_cluster"]).is_false()
	assert_int((c["pieces"] as Array).size()).is_greater_equal(15)


func test_the_shatter_bones_exist_on_the_astrarique_model() -> void:
	var c := _shatter_cfg()
	var scene := load(str(GameData.get_domain("bosses")["astrarique"]["model"]["scene"])) as PackedScene
	var model := scene.instantiate()
	var sk := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	for bone: String in c["pieces"]:
		assert_int(sk.find_bone(bone)).override_failure_message("os absent : " + bone).is_greater_equal(0)
	assert_int(sk.find_bone(str(c["body_bone"]))).is_greater_equal(0)
	model.free()


func test_the_burst_happens_during_the_death_clip() -> void:
	var c := _shatter_cfg()
	var scene := load(str(GameData.get_domain("bosses")["astrarique"]["model"]["scene"])) as PackedScene
	var model := scene.instantiate()
	var ap := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	assert_float(float(c["at_s"])).is_less(ap.get_animation("death").length)
	model.free()


func test_the_body_leaves_a_real_light_and_no_painted_ground_mark() -> void:
	# Juan David, 2026-12-10 : plus de zones peintes au sol ni d'éclairs « en racine » sous les débris
	var shatter: Node3D = auto_free(BossShatter.new())
	add_child(shatter)
	shatter.set("ground_y", 0.5)
	# Act
	var light := shatter.call("residue_light", Vector3(1.0, 1.7, 2.0)) as OmniLight3D
	# Assert : une lumière au-dessus du sol, aucun quad posé à plat, plus de méthode « scar »
	assert_object(light).is_not_null()
	assert_float(light.global_position.y).is_greater(0.5)
	assert_bool(shatter.has_method("scar")).is_false()
	assert_array(shatter.find_children("*", "MeshInstance3D", true, false)).is_empty()


func test_the_debris_never_sink_into_the_ground() -> void:
	# Juan David, 2026-12-10 : les débris restent posés, plus d'enfoncement
	var shatter: Node3D = auto_free(BossShatter.new())
	assert_bool(shatter.has_method("sink")).is_false()
	assert_bool(_shatter_cfg().has("linger_s")).is_false()


func test_split_surface_keeps_the_source_indices_of_each_group() -> void:
	# Mode keep_body : le corps est reconstruit avec les indices d'origine de ses seuls triangles
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3.ZERO, Vector3.RIGHT, Vector3.UP, Vector3.ONE, Vector3.BACK, Vector3.LEFT])
	arrays[Mesh.ARRAY_INDEX] = PackedInt32Array([0, 1, 2, 3, 4, 5])
	arrays[Mesh.ARRAY_BONES] = PackedInt32Array([0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0])
	arrays[Mesh.ARRAY_WEIGHTS] = PackedFloat32Array([1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0])
	var out := BossShatter.split_surface(arrays, PackedInt32Array([0, 2]), [Transform3D.IDENTITY, Transform3D.IDENTITY])
	assert_array(Array(out[0]["src"])).is_equal([0, 1, 2])
	assert_array(Array(out[2]["src"])).is_equal([3, 4, 5])


func test_the_robot_lights_flicker_then_go_out() -> void:
	# 3 coupures en 0,6 s puis extinction en 0,5 s
	assert_float(BossShatter.light_level(-0.1, 3, 0.6, 0.5)).is_equal(1.0)
	assert_float(BossShatter.light_level(0.05, 3, 0.6, 0.5)).is_equal(0.0)   # 1re coupure
	assert_float(BossShatter.light_level(0.15, 3, 0.6, 0.5)).is_greater(0.0)   # rallumage
	assert_float(BossShatter.light_level(1.2, 3, 0.6, 0.5)).is_equal(0.0)   # éteint pour de bon


func test_each_boss_death_names_bones_of_its_model() -> void:
	for boss: String in ["grand_recycleur", "mere_crachat", "contremaitre"]:
		var model_cfg: Dictionary = GameData.get_domain("bosses")[boss]["model"]
		var c: Dictionary = model_cfg["shatter"]
		var model := (load(str(model_cfg["scene"])) as PackedScene).instantiate()
		var sk := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
		var bones: Array = (c.get("pieces", []) as Array).duplicate()
		bones.append(c["body_bone"])
		for sm: Dictionary in c.get("smoke", []):
			bones.append(sm["bone"])
		for key: String in ["crater", "puddle"]:
			if c.has(key):
				bones.append(c[key]["bone"])
		for bone: String in bones:
			assert_int(sk.find_bone(bone)).override_failure_message("%s : os absent %s" % [boss, bone]).is_greater_equal(0)
		model.free()
