extends GdUnitTestSuite
## Audit 2026-12-04 point 44 : métal et rugosité par matériau lus dans les données (`materials`), bridage par défaut
## gardé sinon ; usure procédurale ; détails chauds limités aux teintes laiton / ambre (src/core/painted_look.gd).

const PaintedLook := preload("res://src/core/painted_look.gd")
const GameData := preload("res://src/core/game_data.gd")

const NAME := "piece_peinte"
const OTHER := "autre_piece"


func _mesh_with(mats: Array) -> Node3D:
	var root: Node3D = auto_free(Node3D.new())
	var mi := MeshInstance3D.new()
	var mesh := ArrayMesh.new()
	var box := BoxMesh.new()
	for m: StandardMaterial3D in mats:
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, box.get_mesh_arrays())
		mesh.surface_set_material(mesh.get_surface_count() - 1, m)
	mi.mesh = mesh
	root.add_child(mi)
	return root


func _plain(mat_name: String) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.resource_name = mat_name
	m.metallic = 0.9
	m.roughness = 0.1
	return m


func test_material_values_come_from_data_by_surface_name() -> void:
	var block := {"metallic": 0.3, "surfaces": {NAME: {"metallic": 0.5, "roughness": 0.55, "specular": 0.45}}}
	var mats := PaintedLook.stylize(_mesh_with([_plain(NAME), _plain(OTHER)]), {"materials": block})
	assert_int(mats.size()).is_equal(2)
	var own: BaseMaterial3D = mats[0]
	assert_float(own.metallic).is_equal_approx(0.5, 0.001)
	assert_float(own.roughness).is_equal_approx(0.55, 0.001)
	assert_float(own.metallic_specular).is_equal_approx(0.45, 0.001)
	assert_bool(own.has_meta(PaintedLook.PBR_META)).is_true()
	# Clé commune du bloc : métal réglé, rugosité absente → bridage par défaut
	var shared: BaseMaterial3D = mats[1]
	assert_float(shared.metallic).is_equal_approx(0.3, 0.001)
	assert_float(shared.roughness).is_equal_approx(PaintedLook.ROUGHNESS_MIN, 0.001)


func test_default_clamp_kept_without_data() -> void:
	var mats := PaintedLook.stylize(_mesh_with([_plain(NAME)]), {"materials": {"surfaces": {OTHER: {"metallic": 0.8}}}})
	var mat: BaseMaterial3D = mats[0]
	assert_float(mat.metallic).is_equal_approx(PaintedLook.METALLIC_MAX, 0.001)
	assert_float(mat.roughness).is_equal_approx(PaintedLook.ROUGHNESS_MIN, 0.001)
	assert_bool(mat.has_meta(PaintedLook.PBR_META)).is_false()
	assert_object(mat.roughness_texture).is_null()


func test_wear_adds_procedural_noise_without_image_file() -> void:
	var block := {"roughness": 0.6, "wear": {"size": 16, "seed": 3, "roughness_min": 0.6, "grime": 0.3}}
	var mat: BaseMaterial3D = PaintedLook.stylize(_mesh_with([_plain(NAME)]), {"materials": block})[0]
	assert_bool(mat.roughness_texture is NoiseTexture2D).is_true()
	assert_bool(mat.detail_enabled).is_true()
	assert_bool(mat.detail_albedo is NoiseTexture2D).is_true()
	assert_str(mat.roughness_texture.resource_path).is_empty()
	# Texture partagée entre deux instances (pas de bruit régénéré par ennemi)
	var again: BaseMaterial3D = PaintedLook.stylize(_mesh_with([_plain(NAME)]), {"materials": block})[0]
	assert_object(again.roughness_texture).is_same(mat.roughness_texture)


func test_warm_mask_keeps_brass_and_skips_red_and_grey() -> void:
	var src := Image.create(4, 1, false, Image.FORMAT_RGB8)
	src.set_pixel(0, 0, Color(0.75, 0.58, 0.2))    # laiton
	src.set_pixel(1, 0, Color(0.88, 0.2, 0.12))    # rouge (corps à corps)
	src.set_pixel(2, 0, Color(0.4, 0.4, 0.42))     # acier gris
	src.set_pixel(3, 0, Color(0.45, 0.25, 0.15))   # rouille
	var cfg := {"size": 4, "color": "#D9902E", "hue_min": 0.09, "hue_max": 0.17, "saturation_min": 0.35,
		"value_min": 0.3}
	var src_wide := src.duplicate() as Image
	src_wide.resize(4, 4, Image.INTERPOLATE_NEAREST)
	var mask := PaintedLook.warm_mask(src_wide, cfg)
	assert_float(mask.get_pixel(0, 0).r).is_greater(0.5)
	assert_float(mask.get_pixel(1, 0).get_luminance()).is_equal(0.0)
	assert_float(mask.get_pixel(2, 0).get_luminance()).is_equal(0.0)
	assert_float(mask.get_pixel(3, 0).get_luminance()).is_equal(0.0)


func test_tank_and_contremaitre_have_material_data() -> void:
	var enemies: Dictionary = GameData.load_json("res://assets/data/enemies.json")
	var tank := PaintedLook.material_settings((enemies["materials"] as Dictionary)["tank"], "tank_peint")
	assert_bool(tank.has("metallic") and tank.has("roughness") and tank.has("wear") and tank.has("warm_glow")).is_true()
	var bosses: Dictionary = GameData.load_json("res://assets/data/bosses.json")
	var block: Dictionary = (bosses["contremaitre"]["model"] as Dictionary)["materials"]
	assert_bool(PaintedLook.material_settings(block, "contremaitre_peint").has("roughness")).is_true()
	# La lueur (point faible) garde son réglage d'émission : aucun bloc ne la vise
	assert_bool(PaintedLook.material_settings(block, "contremaitre_lueur").is_empty()).is_true()


func test_baked_maps_take_specular_from_options_else_standard() -> void:
	# Arrange : matière à cartes cuites (rugosité/métal en texture), comme le Contremaître Tripo
	var a := StandardMaterial3D.new()
	a.roughness_texture = ImageTexture.create_from_image(Image.create(2, 2, false, Image.FORMAT_RGB8))
	var b := a.duplicate() as StandardMaterial3D
	# Act
	PaintedLook.stylize_material(a, {"specular": 0.3})
	PaintedLook.stylize_material(b, {})
	# Assert : reflet réglé par les données (2026-12-12, « un peu blanchâtre »), 0,5 PBR sinon
	assert_float(a.metallic_specular).is_equal_approx(0.3, 0.0001)
	assert_float(b.metallic_specular).is_equal_approx(PaintedLook.PBR_SPECULAR, 0.0001)


func test_contremaitre_look_is_toned_down_to_blend_with_the_arena() -> void:
	# Arrange
	const BossModel := preload("res://src/gameplay/bosses/boss_model.gd")
	var model: Dictionary = (GameData.get_domain("bosses")["contremaitre"] as Dictionary)["model"]
	# Act
	var o := BossModel.look_options(model)
	var plain := BossModel.look_options({})
	# Assert : liseré moins blanc et reflet sous le PBR standard ; les autres boss gardent le rendu habituel
	assert_float(float(o["rim"]) * (1.0 - float(o["rim_tint"]))).is_less(0.3 * (1.0 - 0.2))
	assert_float(float(o["specular"])).is_less(PaintedLook.PBR_SPECULAR)
	assert_float(float(plain["rim"])).is_equal(0.3)
	assert_float(float(plain["rim_tint"])).is_equal(0.2)
	assert_bool(plain.has("specular")).is_false()
