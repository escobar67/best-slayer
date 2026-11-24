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
	var sfx: Dictionary = GameData.get_domain("hero_fantassin").get("sfx", {})
	assert_bool(sfx.is_empty()).is_false()
	for key: String in sfx:
		if key.begins_with("_"):
			continue
		assert_bool(events.has(str(sfx[key]))).override_failure_message("son inconnu : %s -> %s" % [key, sfx[key]]).is_true()


func test_frequent_attack_sounds_have_several_variants() -> void:
	var events: Dictionary = GameData.get_domain("audio").get("events", {})
	for id: String in ["fantassin_swing", "fantassin_impact", "fantassin_finisher", "crit"]:
		assert_int((events[id]["files"] as Array).size()).is_greater_equal(3)


func test_slash_grows_with_reach_but_only_partly_and_never_past_the_cap() -> void:
	var FantassinFx: GDScript = load("res://src/vfx/fantassin_fx.gd")
	assert_float(FantassinFx.call("slash_growth", 1.0, 0.7, 1.8)).is_equal_approx(1.0, 0.0001)
	assert_float(FantassinFx.call("slash_growth", 1.5, 0.7, 1.8)).is_equal_approx(1.35, 0.0001)
	assert_float(FantassinFx.call("slash_growth", 4.0, 0.7, 1.8)).is_equal_approx(1.8, 0.0001)
	# Une portée réduite ne rétrécit jamais l'entaille
	assert_float(FantassinFx.call("slash_growth", 0.5, 0.7, 1.8)).is_equal_approx(1.0, 0.0001)

