extends GdUnitTestSuite
## Alcôves de La Fonderie éclairées (rendu AAA du 2026-12-07, moodboard/arene-industrielle.png) : les réglages de
## `arena_fonderie.json > alcoves` arrivent sur les lumières de travée et le fond des alcôves.

const GameData := preload("res://src/core/game_data.gd")
const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")


func _decor() -> Node3D:
	var d := FonderieDecor.new() as Node3D
	d.set("steam", false)
	add_child(d)
	auto_free(d)
	return d


func _cfg() -> Dictionary:
	GameData.load_all()
	return GameData.get_domain("arena_fonderie").get("alcoves", {})


func test_every_bay_light_takes_the_alcove_settings() -> void:
	# Arrange
	var cfg := _cfg()
	# Act
	var lights := _decor().find_children("*", "OmniLight3D", true, false) \
		.filter(func(n: Node) -> bool: return not n.name.begins_with("Brasero") and n.name != "LueurFocale" \
				and not n.name.begins_with("Porte"))   # lumières de la porte de forge (apparition C2) : à part
	# Assert : 4 côtés × 6 travées, sans ombre, réglées par les données (feux de forge et haut-fourneau à part : constat 6) ;
	# la travée de la porte de forge garde sa lumière, teintée forge (« PorteAlcove », vérifiée à part)
	assert_int(lights.size()).is_equal(23)
	for l: OmniLight3D in lights:
		assert_float(l.light_energy).is_equal_approx(float(cfg["light_energy"]), 0.001)
		assert_float(l.omni_range).is_equal_approx(float(cfg["light_range"]), 0.001)
		assert_bool(l.shadow_enabled).is_false()


func test_alcove_back_wall_is_lit_stone_not_a_black_hole() -> void:
	# Arrange
	var d := _decor()
	# Act
	var back := d.get("stone_dark") as StandardMaterial3D
	# valeur perçue = teinte × gris moyen de la pierre scannée (`relief > scans > dark > mean`), sinon la teinte seule
	var lum := back.albedo_color.get_luminance()
	if back.albedo_texture != null:
		var scans: Dictionary = GameData.get_domain("arena_fonderie")["relief"]["scans"]
		lum *= float(scans["dark"]["mean"])
	# Assert : assez clair pour que la lumière y dessine quelque chose (avant : 0,04)
	assert_float(lum).is_greater(0.12)
	assert_float(lum).is_less(0.3)   # reste plus sombre que la façade


func test_alcove_back_wall_wears_scanned_masonry() -> void:
	# Arrange
	var d := _decor()
	# Act
	var back := d.get("stone_dark") as StandardMaterial3D
	# Assert : vraie maçonnerie CC0 (relief compris) en triplanaire monde, plus un aplat sombre (2026-12-18)
	assert_object(back.albedo_texture).is_not_null()
	assert_object(back.normal_texture).is_not_null()
	assert_bool(back.uv1_world_triplanar).is_true()


func test_bay_light_sits_in_front_of_the_press() -> void:
	# Arrange / Act
	var z := float(_cfg()["light_z"])
	# Assert : entre l'arcade (1,6 m) et la face avant de la presse (2,9 m)
	assert_float(z).is_between(1.6, 2.9)


func test_neon_tubes_glow_above_the_bloom_threshold() -> void:
	# Arrange / Act : un matériau « sans ombrage » ignore l'émission (tube à 0,93, jamais de lueur)
	var neon := _decor().get("neon") as StandardMaterial3D
	# Assert
	assert_int(neon.shading_mode).is_not_equal(BaseMaterial3D.SHADING_MODE_UNSHADED)
	assert_float(neon.emission_energy_multiplier * neon.emission.get_luminance()).is_greater(2.0)


func test_door_bay_light_glows_like_the_forge() -> void:
	# Arrange
	var door: Dictionary = GameData.get_domain("arena_fonderie").get("boss_door", {})
	# Act
	var l := _decor().find_child("PorteAlcove", true, false) as OmniLight3D
	# Assert : derrière la porte, plus de néon froid qui blanchissait la brèche
	assert_object(l).is_not_null()
	assert_bool(l.light_color.is_equal_approx(Color(str(door["light_color"])))).is_true()
	assert_float(l.light_energy).is_equal_approx(float(door["light_energy"]), 0.001)


func test_walls_and_arches_wear_full_scanned_masonry() -> void:
	# Arrange
	var d := _decor()
	# Act
	var stone := d.get("stone") as ShaderMaterial
	# Assert : murs, piliers et arcades en maçonnerie scannée entière (2026-12-18, rendu réaliste), plus en blocs dessinés
	assert_float(float(stone.get_shader_parameter("scan_full"))).is_equal(1.0)
	assert_object(stone.get_shader_parameter("scan_albedo")).is_not_null()
	assert_object(stone.get_shader_parameter("scan_ao")).is_not_null()
