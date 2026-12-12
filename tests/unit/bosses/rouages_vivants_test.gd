extends GdUnitTestSuite
## Rouages d'épaule du Grand Recycleur (rouages_vivants.gd) : vitesse de rotation, étincelles, réglages.

const RouagesVivants := preload("res://src/gameplay/bosses/rouages_vivants.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_a_gear_at_60_rpm_turns_a_full_circle_in_one_second() -> void:
	assert_float(RouagesVivants.angle_after(60.0, 0.25)).is_equal_approx(TAU * 0.25, 0.0001)
	assert_float(RouagesVivants.angle_after(60.0, 1.0)).is_equal_approx(0.0, 0.0001)


func test_sparks_come_back_within_the_configured_interval() -> void:
	var cfg := {"spark_every_s": [0.5, 1.6]}
	for n in 20:
		var d := RouagesVivants.spark_delay(1, n, cfg)
		assert_float(d).is_between(0.5, 1.6)
	assert_float(RouagesVivants.spark_delay(0, 3, cfg)).is_equal(RouagesVivants.spark_delay(0, 3, cfg))


func test_the_recycleur_gears_spin_on_its_shoulder_saws() -> void:
	var model_cfg: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]["model"]
	var model := (load(str(model_cfg["scene"])) as PackedScene).instantiate()
	add_child(model)
	var node := RouagesVivants.install(model, model_cfg["rouages_vivants"])
	assert_object(node).is_not_null()
	assert_float(float(model_cfg["rouages_vivants"]["rpm"])).is_greater(100.0)   # « à plein régime »
	model.queue_free()


func test_more_sparks_the_faster_the_saw_spins() -> void:
	# Arrange : retour de Juan David du 2026-12-11, « des étincelles qui augmentent avec la vitesse de rotation »
	var cfg: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]["model"]["rouages_vivants"]
	# Act / Assert
	assert_float(RouagesVivants.spark_share(float(cfg["spark_min_rpm"]) - 1.0, cfg)).is_equal(0.0)
	assert_float(RouagesVivants.spark_share(float(cfg["rpm"]), cfg)).is_greater(0.0)
	assert_float(RouagesVivants.spark_share(float(cfg["rpm"]) * 2.0, cfg)).is_greater(
			RouagesVivants.spark_share(float(cfg["rpm"]), cfg))
	assert_float(RouagesVivants.spark_share(float(cfg["spark_full_rpm"]) * 2.0, cfg)).is_equal(1.0)


func test_a_saw_spins_on_its_own_center() -> void:
	# Arrange
	var axis := Vector3(0.0, -0.76, -0.64).normalized()
	var center := Vector3(0.1, -0.05, 0.02)
	# Act
	var spin := RouagesVivants.spin_about(Quaternion.IDENTITY, axis, center, 1.3)
	var moved := (spin[0] as Quaternion) * center + (spin[1] as Vector3)
	# Assert : le centre du disque ne bouge pas, un point du bord tourne
	assert_vector(moved).is_equal_approx(center, Vector3.ONE * 0.0001)
	var rim := center + axis.cross(Vector3.RIGHT).normalized() * 0.38
	assert_float(((spin[0] as Quaternion) * rim + (spin[1] as Vector3)).distance_to(rim)).is_greater(0.1)


func test_only_the_saw_disks_hang_on_the_saw_bones() -> void:
	# Arrange : « faire tourner les rouages fait tourner toute l'épaule » (2026-12-11) : le GLB a des scies à part
	var model_cfg: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]["model"]
	var rv: Dictionary = model_cfg["rouages_vivants"]
	var model := (load(str(model_cfg["scene"])) as PackedScene).instantiate() as Node3D
	add_child(model)
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var mi: MeshInstance3D = null
	for n in model.find_children("*", "MeshInstance3D", true, false):
		if (n as MeshInstance3D).skin != null:
			mi = n
	var arrays := mi.mesh.surface_get_arrays(0)
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
	var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
	var per := bones.size() / verts.size()
	for k in (rv["bones"] as Array).size():
		var bone := sk.find_bone(str(rv["bones"][k]))
		var bind := -1
		for b in mi.skin.get_bind_count():
			if mi.skin.get_bind_bone(b) == bone or mi.skin.get_bind_name(b) == str(rv["bones"][k]):
				bind = b
		var to_bone := mi.skin.get_bind_pose(bind)
		var c: Array = rv["center_local"][k]
		var center := Vector3(float(c[0]), float(c[1]), float(c[2]))
		var far := 0
		var carried := 0
		for v in verts.size():
			for s in per:
				if bones[v * per + s] == bind and weights[v * per + s] > 0.01:
					carried += 1
					if (to_bone * verts[v]).distance_to(center) > float(rv["saw_radius_m"]) + 0.12:
						far += 1
		# Assert : la scie porte des sommets, tous dans son disque
		assert_int(carried).is_greater(300)
		assert_int(far).override_failure_message("%s : %d sommets hors du disque" % [rv["bones"][k], far]).is_equal(0)
	model.queue_free()


func test_gears_spin_faster_than_before_and_blur_at_speed() -> void:
	# Arrange : « accélère encore plus la vitesse de rotation des rouages » (2026-12-12, avant : 240 tours/min)
	var cfg: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]["model"]["rouages_vivants"]
	# Assert
	assert_float(float(cfg["rpm"])).is_greater_equal(600.0)
	assert_float(RouagesVivants.blur_share(float(cfg["rpm"]), cfg)).is_greater(0.9)
	assert_float(RouagesVivants.blur_share(0.0, cfg)).is_equal(0.0)


func test_sparks_stream_without_pause_at_resting_speed() -> void:
	# « des petites étincelles sur les rouages [...] il n'y en a toujours pas » (2026-12-12)
	var cfg: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]["model"]["rouages_vivants"]
	assert_float(RouagesVivants.stream_rate(float(cfg["rpm"]), cfg)).is_greater_equal(40.0)
	assert_float(RouagesVivants.stream_rate(0.0, cfg)).is_equal(0.0)


func test_each_saw_gets_its_own_spark_stream_light_and_blur() -> void:
	# Arrange
	var model_cfg: Dictionary = GameData.get_domain("bosses")["grand_recycleur"]["model"]
	var model := (load(str(model_cfg["scene"])) as PackedScene).instantiate()
	add_child(model)
	# Act
	var node := RouagesVivants.install(model, model_cfg["rouages_vivants"])
	# Assert : un émetteur dédié par scie (jamais pris par le réservoir des autres effets), lueur et 2 disques de flou
	var saws := (model_cfg["rouages_vivants"]["bones"] as Array).size()
	assert_int(node.find_children("*", "GPUParticles3D", false, false).size()).is_equal(saws)
	assert_int(node.find_children("*", "OmniLight3D", false, false).size()).is_equal(saws)
	assert_int(node.find_children("FlouScie*", "MeshInstance3D", false, false).size()).is_equal(saws * 2)
	model.queue_free()
