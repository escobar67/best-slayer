extends GdUnitTestSuite
## Couvre : audit AAA du 2026-12-09, constat 5 (direction artistique) — liseré d'accent des héros
## (src/vfx/hero_accent.gd ; feedback.json > hero_accent ; heroes/<id>.json > look > accent) et matières harmonisées
## des 4 modèles Tripo (src/core/toon.gd : tint, roughness_scale, metallic_scale). Réglages lus depuis les données.

const HeroAccent := preload("res://src/vfx/hero_accent.gd")
const Toon := preload("res://src/core/toon.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const GameData := preload("res://src/core/game_data.gd")
## Couleurs réservées (design/art/art-bible.md § 4) : rouge corps à corps, vert acide tirs, orange feu, bleu foudre,
## violet Faille, or récompenses.
const RESERVED := ["#E0331F", "#6CFF4F", "#FF8A1F", "#3FA8FF", "#9B4DFF", "#FFC93C"]
## Un accent n'imite une couleur réservée que s'il en a la teinte (à moins de HUE_GAP_DEG) ET la saturation.
const HUE_GAP_DEG := 25.0
const PALE_SATURATION := 0.45


func before() -> void:
	GameData.load_all()


func _look(id: String) -> Dictionary:
	return Roster.data(id).get("look", {}) as Dictionary


func _hue_gap_deg(a: Color, b: Color) -> float:
	var d := absf(a.h - b.h) * 360.0
	return minf(d, 360.0 - d)


func test_shared_settings_come_from_data() -> void:
	var shared := HeroAccent.shared_config()
	assert_bool(shared.is_empty()).is_false()
	for key in ["enabled", "layer", "energy", "range", "back_m", "up_m"]:
		assert_bool(shared.has(key)).override_failure_message("feedback.json > hero_accent sans %s" % key).is_true()
	assert_bool(bool(shared["enabled"])).is_true()


func test_every_hero_has_an_active_accent_from_data() -> void:
	for id: String in Roster.IDS:
		var c := HeroAccent.config(HeroAccent.shared_config(), _look(id))
		assert_bool(HeroAccent.active(c)).override_failure_message("%s : pas de liseré d'accent" % id).is_true()


func test_fantassin_accent_is_the_art_bible_turquoise() -> void:
	var c := HeroAccent.config(HeroAccent.shared_config(), _look("fantassin"))
	assert_that((c["color"] as Color).to_html(false).to_upper()).is_equal("40F2D9")


func test_accents_avoid_reserved_danger_colors() -> void:
	for id: String in Roster.IDS:
		var accent := Color.html(str(_look(id)["accent"]))
		for hex: String in RESERVED:
			var reserved := Color.html(hex)
			var looks_alike := _hue_gap_deg(accent, reserved) < HUE_GAP_DEG and accent.s > PALE_SATURATION
			assert_bool(looks_alike).override_failure_message("%s : accent %s trop proche de %s" % [
				id, accent.to_html(false), hex]).is_false()


func test_accents_are_distinct_between_heroes() -> void:
	for i in Roster.IDS.size():
		for j in range(i + 1, Roster.IDS.size()):
			var a := Color.html(str(_look(Roster.IDS[i])["accent"]))
			var b := Color.html(str(_look(Roster.IDS[j])["accent"]))
			var d := Vector3(a.r - b.r, a.g - b.g, a.b - b.b).length()
			assert_float(d).override_failure_message("%s / %s trop proches" % [Roster.IDS[i], Roster.IDS[j]]) \
				.is_greater_equal(0.25)


func test_config_merges_hero_color_and_energy_multiplier() -> void:
	var c := HeroAccent.config({"_doc": "note", "enabled": true, "energy": 2.0}, {"accent": "#40F2D9", "accent_energy": 1.5})
	assert_float(float(c["energy"])).is_equal_approx(3.0, 0.0001)
	assert_bool(c.has("_doc")).is_false()
	assert_bool(HeroAccent.active(c)).is_true()


func test_missing_color_or_disabled_means_no_accent() -> void:
	assert_bool(HeroAccent.active(HeroAccent.config({"enabled": true, "energy": 2.0}, {}))).is_false()
	assert_bool(HeroAccent.active(HeroAccent.config({"enabled": false, "energy": 2.0}, {"accent": "#FFFFFF"}))).is_false()
	assert_bool(HeroAccent.active(HeroAccent.config({"enabled": true, "energy": 2.0}, {"accent": "pas une couleur"}))) \
		.is_false()


func test_layer_mask_is_one_render_layer() -> void:
	assert_int(HeroAccent.layer_mask({"layer": 12})).is_equal(2048)
	assert_int(HeroAccent.layer_mask({"layer": 1})).is_equal(1)
	assert_int(HeroAccent.layer_mask({"layer": 99})).is_equal(1 << 19)


func test_light_sits_behind_the_hero_seen_from_the_camera() -> void:
	var c := {"back_m": 1.0, "up_m": 2.0, "side_m": 0.0}
	var pos := HeroAccent.light_position(Vector3.ZERO, Vector3(0.0, 3.0, 5.0), c)
	assert_vector(pos).is_equal_approx(Vector3(0.0, 2.0, -1.0), Vector3.ONE * 0.0001)
	# Caméra à la verticale du héros : direction par défaut, jamais NaN
	var top := HeroAccent.light_position(Vector3.ZERO, Vector3(0.0, 5.0, 0.0), c)
	assert_bool(is_finite(top.x) and is_finite(top.z)).is_true()


func test_install_lights_only_the_hero_layer() -> void:
	var hero := Node3D.new()
	var model := Node3D.new()
	var mesh := MeshInstance3D.new()
	mesh.mesh = BoxMesh.new()
	model.add_child(mesh)
	hero.add_child(model)
	add_child(hero)
	var node := HeroAccent.install(hero, model, _look("severe"))
	assert_object(node).is_not_null()
	var mask := HeroAccent.layer_mask(HeroAccent.shared_config())
	var light := node.get("light") as OmniLight3D
	assert_int(light.light_cull_mask).is_equal(mask)
	assert_bool(light.shadow_enabled).is_false()
	assert_float(light.light_volumetric_fog_energy).is_equal(0.0)
	assert_int(mesh.layers & mask).is_equal(mask)
	assert_int(mesh.layers & 1).is_equal(1)   # le héros reste sur le calque du monde (caméra, autres lumières)
	hero.free()


func test_albedo_factor_combines_brightness_and_tint() -> void:
	var f := Toon.albedo_factor({"brightness": 2.0, "tint": "#FF8000"})
	assert_float(f.r).is_equal_approx(2.0, 0.01)
	assert_float(f.g).is_equal_approx(1.004, 0.01)
	assert_float(f.b).is_equal_approx(0.0, 0.01)
	assert_that(Toon.albedo_factor({})).is_equal(Color.WHITE)


func test_baked_maps_follow_roughness_and_metallic_scales() -> void:
	var img := Image.create(4, 4, false, Image.FORMAT_RGB8)
	var mat := StandardMaterial3D.new()
	mat.roughness_texture = ImageTexture.create_from_image(img)
	Toon.stylize_material(mat, {"roughness_scale": 0.8, "metallic_scale": 0.5})
	assert_float(mat.roughness).is_equal_approx(0.8, 0.0001)
	assert_float(mat.metallic).is_equal_approx(0.5, 0.0001)
	var plain := StandardMaterial3D.new()
	plain.roughness_texture = ImageTexture.create_from_image(img)
	Toon.stylize_material(plain, {})
	assert_float(plain.roughness).is_equal(1.0)
	assert_float(plain.metallic).is_equal(1.0)


func test_every_hero_material_block_is_in_range() -> void:
	for id: String in Roster.IDS:
		var look := _look(id)
		for key in ["roughness_scale", "metallic_scale"]:
			assert_bool(look.has(key)).override_failure_message("%s : look sans %s" % [id, key]).is_true()
			assert_float(float(look[key])).is_between(0.0, 1.0)
		assert_bool(Color.html_is_valid(str(look.get("tint", "")))).override_failure_message("%s : tint" % id).is_true()
		assert_float(float(look.get("brightness", 1.0))).is_between(0.5, 2.0)
		assert_float(float(look.get("saturation", 1.0))).is_between(0.3, 1.2)


func test_saturation_option_desaturates_the_albedo_texture_once() -> void:
	# Arrange : texture rouge pur
	var img := Image.create(4, 4, false, Image.FORMAT_RGB8)
	img.fill(Color(1.0, 0.0, 0.0))
	var source := ImageTexture.create_from_image(img)
	var a := StandardMaterial3D.new()
	a.albedo_texture = source
	var b := StandardMaterial3D.new()
	b.albedo_texture = source
	# Act
	Toon.stylize_material(a, {"saturation": 0.0})
	Toon.stylize_material(b, {"saturation": 0.0})
	# Assert : gris, et la même texture partagée par les deux matériaux
	assert_object(a.albedo_texture).is_not_same(source)
	assert_object(b.albedo_texture).is_same(a.albedo_texture)
	var px := a.albedo_texture.get_image().get_pixel(1, 1)
	assert_float(absf(px.r - px.g)).is_less(0.02)
	assert_float(absf(px.g - px.b)).is_less(0.02)


func test_saturation_one_keeps_the_source_texture() -> void:
	var img := Image.create(4, 4, false, Image.FORMAT_RGB8)
	var source := ImageTexture.create_from_image(img)
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = source
	Toon.stylize_material(mat, {"saturation": 1.0})
	assert_object(mat.albedo_texture).is_same(source)
