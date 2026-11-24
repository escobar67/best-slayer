extends GdUnitTestSuite
## Boîte à outils des effets AAA (chantier attaques AAA, 2026-11-23) : maillages en volume, réservoir de gerbes,
## sons d'attaque par héros. Présentation seulement : ces tests verrouillent les formes et les plafonds, pas le rendu.

const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const GameData := preload("res://src/core/game_data.gd")

const RADIUS := 2.8
const HALF_DEG := 70.0
const WIDTH := 1.2
const THICKNESS := 0.34


func test_crescent_volume_keeps_its_thickness_seen_from_the_side() -> void:
	# Arrange / Act
	var mesh := FxMeshes.crescent_volume(RADIUS, HALF_DEG, WIDTH, THICKNESS, 1.0)
	var box := mesh.get_aabb()
	# Assert : un ruban plat aurait une hauteur nulle ; le croissant plein garde presque toute son épaisseur
	assert_float(box.size.y).is_greater(THICKNESS * 0.8)
	assert_float(box.size.y).is_less_equal(THICKNESS + 0.001)
	assert_float(box.size.x).is_greater(RADIUS)


func test_crescent_volume_is_built_once_then_reused() -> void:
	var first := FxMeshes.crescent_volume(RADIUS, HALF_DEG, WIDTH, THICKNESS, 1.0)
	var again := FxMeshes.crescent_volume(RADIUS, HALF_DEG, WIDTH, THICKNESS, 1.0)
	var mirrored := FxMeshes.crescent_volume(RADIUS, HALF_DEG, WIDTH, THICKNESS, -1.0)
	assert_object(again).is_same(first)
	assert_object(mirrored).is_not_same(first)


func test_spear_runs_forward_along_minus_z_for_its_whole_length() -> void:
	var length := 5.0
	var box := FxMeshes.spear(length, 0.55, 0.4).get_aabb()
	assert_float(box.position.z).is_equal_approx(-length, 0.01)
	assert_float(box.end.z).is_equal_approx(0.0, 0.01)
	assert_float(box.size.y).is_greater(0.3)
	assert_float(box.size.x).is_greater(0.2)


func test_bursts_reuse_a_capped_pool_and_drop_the_overflow() -> void:
	# Arrange
	var host := Node3D.new()
	add_child(host)
	auto_free(host)
	# Act : plus de gerbes que le réservoir n'en contient, toutes encore en train d'émettre
	var sent := 0
	for i in FxBursts.POOL_MAX + 5:
		if FxBursts.emit(host, FxBursts.SPARKS, Vector3(i, 1, 0), Vector3.UP, Color.WHITE, 12):
			sent += 1
	# Assert : jamais plus d'émetteurs que le plafond ; le surplus est omis, pas mis en file
	var sparks := 0
	var holder := get_tree().current_scene.get_meta(FxBursts.POOL_META) as Node if get_tree().current_scene != null \
		else host.get_meta(FxBursts.POOL_META) as Node
	for c in holder.get_children():
		if int(c.get_meta(&"kind", -1)) == FxBursts.SPARKS:
			sparks += 1
	assert_int(sparks).is_less_equal(FxBursts.POOL_MAX)
	assert_int(sent).is_less_equal(FxBursts.POOL_MAX)
	assert_int(sent).is_greater(0)
	holder.queue_free()


func test_burst_outside_the_tree_or_empty_is_refused() -> void:
	var orphan := Node3D.new()
	assert_bool(FxBursts.emit(orphan, FxBursts.SPARKS, Vector3.ZERO, Vector3.UP, Color.WHITE, 8)).is_false()
	orphan.free()
	var host := Node3D.new()
	add_child(host)
	auto_free(host)
	assert_bool(FxBursts.emit(host, FxBursts.EMBERS, Vector3.ZERO, Vector3.UP, Color.WHITE, 0)).is_false()


func test_every_hero_attack_sound_points_to_a_known_event() -> void:
	var events: Dictionary = GameData.get_domain("audio").get("events", {})
	for domain in ["hero_fantassin", "hero_severe", "hero_breche"]:
		var sfx: Dictionary = GameData.get_domain(domain).get("sfx", {})
		assert_bool(sfx.is_empty()).override_failure_message(domain).is_false()
		for key: String in sfx:
			if key.begins_with("_"):
				continue
			assert_bool(events.has(str(sfx[key]))).override_failure_message("son inconnu : %s %s -> %s" % [domain, key, sfx[key]]).is_true()


func test_frequent_attack_sounds_have_several_variants() -> void:
	var events: Dictionary = GameData.get_domain("audio").get("events", {})
	for id: String in ["fantassin_swing", "fantassin_impact", "fantassin_finisher", "crit", "severe_swing", "severe_impact",
			"severe_finisher", "breche_swing", "breche_impact", "breche_finisher", "breche_quake", "breche_dash"]:
		assert_int((events[id]["files"] as Array).size()).is_greater_equal(3)


func test_ashlar_is_a_closed_unit_block_with_glowing_chamfers() -> void:
	# Arrange / Act : pierre de taille de Brèche (2026-11-24)
	var mesh := FxMeshes.ashlar(0.08)
	var box := mesh.get_aabb()
	var arrays := mesh.surface_get_arrays(0)
	var colors: PackedColorArray = arrays[Mesh.ARRAY_COLOR]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	# Assert : cube unité posé sur y = 0, centré en X et Z (mis à l'échelle par nœud)
	assert_float(box.position.y).is_equal_approx(0.0, 0.001)
	assert_float(box.size.x).is_equal_approx(1.0, 0.001)
	assert_float(box.size.y).is_equal_approx(1.0, 0.001)
	assert_float(box.size.z).is_equal_approx(1.0, 0.001)
	# 6 faces + 12 chanfreins (2 triangles chacun) + 8 coins = 44 triangles
	assert_int(verts.size()).is_equal(44 * 3)
	# Les joints (chanfreins et coins) sont marqués pour s'allumer, les faces non
	var marked := 0
	for c in colors:
		if c.r > 0.5:
			marked += 1
	assert_int(marked).is_equal((12 * 2 + 8) * 3)
	# Normales plates tournées vers l'extérieur, triangles dans le sens horaire vu de l'extérieur (face avant Godot)
	for i in range(0, verts.size(), 3):
		var mid := (verts[i] + verts[i + 1] + verts[i + 2]) / 3.0 - Vector3(0.0, 0.5, 0.0)
		assert_float(normals[i].dot(mid)).is_greater(0.0)
		var winding := (verts[i + 1] - verts[i]).cross(verts[i + 2] - verts[i])
		assert_float(winding.dot(normals[i])).is_less(0.0)


func test_flame_tongue_is_a_solid_seen_from_every_side() -> void:
	# Arrange / Act : langue de flamme de Sévère (2026-11-24)
	var height := 1.6
	var radius := 0.3
	var box := FxMeshes.flame_tongue(height, radius, 0.3, 0.0).get_aabb()
	# Assert : elle monte de 0 à `height` et garde de l'épaisseur sur les deux axes horizontaux (pas un panneau plat)
	assert_float(box.position.y).is_equal_approx(0.0, 0.01)
	assert_float(box.end.y).is_equal_approx(height, 0.01)
	assert_float(box.size.x).is_greater(radius)
	assert_float(box.size.z).is_greater(radius * 0.8)


func test_trail_is_bounded_and_vanishes_when_its_parent_stops() -> void:
	# Arrange
	var FxTrail: GDScript = load("res://src/vfx/aaa/fx_trail.gd")
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	var trail := FxTrail.call("make", StandardMaterial3D.new(), 0.2, 40, 6.0) as MeshInstance3D
	host.add_child(trail)
	# Act : le parent file à 12 m/s pendant 20 images
	for i in 20:
		trail.call("sample", Vector3(0.0, 1.0, -0.2 * float(i)), 1.0 / 60.0)
	trail.call("_rebuild")
	# Assert : nombre de points plafonné, tube visible en mouvement
	assert_int(int(trail.get("points"))).is_equal(FxTrail.get("MAX_POINTS"))
	assert_int(trail.call("vertex_count")).is_equal(int(trail.get("points")) * (int(FxTrail.get("SIDES")) + 1))
	assert_bool(trail.visible).is_true()
	# Act : le parent s'arrête ; Assert : la traîne s'éteint d'elle-même
	for i in 40:
		trail.call("sample", Vector3(0.0, 1.0, -4.0), 1.0 / 60.0)
	trail.call("_rebuild")
	assert_bool(trail.visible).is_false()


func test_trail_restarts_instead_of_stretching_across_a_teleport() -> void:
	# Arrange : traîne en mouvement
	var FxTrail: GDScript = load("res://src/vfx/aaa/fx_trail.gd")
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	var trail := FxTrail.call("make", StandardMaterial3D.new(), 0.2, 10, 6.0) as MeshInstance3D
	host.add_child(trail)
	for i in 10:
		trail.call("sample", Vector3(0.0, 1.0, -0.2 * float(i)), 1.0 / 60.0)
	# Act : le parent saute de 30 m (réapparition)
	trail.call("sample", Vector3(30.0, 1.0, 0.0), 1.0 / 60.0)
	trail.call("_rebuild")
	# Assert : vitesse remise à zéro, aucun tube tiré entre les deux positions
	assert_bool(trail.visible).is_false()


func test_slash_grows_with_reach_but_only_partly_and_never_past_the_cap() -> void:
	var FantassinFx: GDScript = load("res://src/vfx/fantassin_fx.gd")
	assert_float(FantassinFx.call("slash_growth", 1.0, 0.7, 1.8)).is_equal_approx(1.0, 0.0001)
	assert_float(FantassinFx.call("slash_growth", 1.5, 0.7, 1.8)).is_equal_approx(1.35, 0.0001)
	assert_float(FantassinFx.call("slash_growth", 4.0, 0.7, 1.8)).is_equal_approx(1.8, 0.0001)
	# Une portée réduite ne rétrécit jamais l'entaille
	assert_float(FantassinFx.call("slash_growth", 0.5, 0.7, 1.8)).is_equal_approx(1.0, 0.0001)


# --- Lame boomerang et dash du Fantassin (2026-11-24) ---

func test_boomerang_spin_adds_volume_crescents_that_turn_with_the_blade() -> void:
	var FantassinFx: GDScript = load("res://src/vfx/fantassin_fx.gd")
	var spinner := Node3D.new()
	add_child(spinner)
	auto_free(spinner)
	var arcs := int((FantassinFx.call("cfg") as Dictionary)["boomerang"]["arcs"])
	var holder := FantassinFx.call("boomerang_spin", spinner) as Node3D
	assert_object(holder).is_not_null()
	assert_object(holder.get_parent()).is_same(spinner)
	assert_int(holder.get_child_count()).is_equal(arcs)
	# En volume : chaque croissant garde une épaisseur
	var mesh := (holder.get_child(0) as MeshInstance3D).mesh
	assert_float(mesh.get_aabb().size.y).is_greater(0.1)


func test_boomerang_flies_banked_so_it_reads_from_the_game_camera() -> void:
	var FantassinFx: GDScript = load("res://src/vfx/fantassin_fx.gd")
	assert_float(float(FantassinFx.call("boomerang_bank"))).is_greater(deg_to_rad(10.0))
	var blade := (load("res://src/gameplay/player/boomerang.gd") as GDScript).new() as Node3D
	blade.set("direction", Vector3.FORWARD)
	blade.set_physics_process(false)
	add_child(blade)
	auto_free(blade)
	var spinner := blade.get("_spinner") as Node3D
	# Le pivot qui tourne est porté par un pivot incliné autour de l'axe de course : son axe de rotation n'est plus vertical
	assert_float(spinner.global_basis.y.normalized().dot(Vector3.UP)).is_less(0.99)
	assert_float(absf(spinner.global_basis.y.normalized().dot(Vector3.FORWARD))).is_less(0.01)


func test_dash_burst_draws_its_lance_in_aaa_style() -> void:
	var FantassinFx: GDScript = load("res://src/vfx/fantassin_fx.gd")
	var host := Node3D.new()
	add_child(host)
	auto_free(host)
	var drawn: bool = FantassinFx.call("dash_burst", host, Vector3.ZERO, Vector3.FORWARD, 3.6)
	assert_bool(drawn).is_true()
	assert_int(host.find_children("*", "MeshInstance3D", true, false).size()).is_greater_equal(1)
	var pool := get_tree().current_scene.get_meta(FxBursts.POOL_META) as Node if get_tree().current_scene != null else null
	if pool != null:
		pool.queue_free()

