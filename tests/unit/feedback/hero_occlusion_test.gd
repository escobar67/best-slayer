# Occlusion caméra en mêlée (audit visuel du 2026-12-03, axe 5) : règles pures de `HeroOcclusion` (ennemis
# translucides devant le héros, trou de décor) et branchement du trou dans les matériaux du décor.
extends GdUnitTestSuite

const HeroOcclusion := preload("res://src/vfx/hero_occlusion.gd")
const GameData := preload("res://src/core/game_data.gd")

## Réglages de référence des tests (indépendants des données jouées).
const CFG := {"enemy_depth_margin_m": 0.4, "enemy_max_transparency": 0.6, "coverage_gain": 2.0,
	"enemy_near_camera_m": [2.0, 3.0], "decor_radius_scale": 1.5, "decor_radius_min": 0.05, "decor_radius_max": 0.3,
	"decor_aspect": 1.3, "decor_depth_margin_m": 0.7, "decor_feather": 0.35}
## Matériaux du décor qui doivent se percer devant le héros (pierre, murs, grilles, panneaux des trois arènes).
const DECOR_SHADERS := ["res://assets/shaders/arena_stone.gdshader", "res://assets/shaders/fonderie_stone.gdshader",
	"res://assets/shaders/fonderie_wall.gdshader", "res://assets/shaders/fonderie_grate.gdshader",
	"res://assets/shaders/radome/radome_panel.gdshader", "res://assets/shaders/radome/radome_concrete.gdshader",
	"res://assets/shaders/radome/radome_rock.gdshader", "res://assets/shaders/radome/radome_hazard.gdshader"]
## Sols : jamais percés (on ne marche pas sur du vide).
const FLOOR_SHADERS := ["res://assets/shaders/arena_floor.gdshader", "res://assets/shaders/fonderie_floor.gdshader",
	"res://assets/shaders/pbr_floor.gdshader"]


func test_enemy_behind_the_hero_stays_opaque() -> void:
	# Arrange / Act : ennemi à 6 m de la caméra, héros à 5 m, il recouvre tout le héros
	var t := HeroOcclusion.enemy_fade_target(6.0, 5.0, 1.0, CFG)
	# Assert
	assert_float(t).is_equal(0.0)


func test_enemy_level_with_the_hero_stays_opaque() -> void:
	# Arrange / Act : dans la marge de profondeur (0,4 m), même en recouvrant le héros
	var t := HeroOcclusion.enemy_fade_target(4.7, 5.0, 1.0, CFG)
	# Assert
	assert_float(t).is_equal(0.0)


func test_enemy_in_front_covering_the_hero_reaches_max_transparency() -> void:
	# Arrange / Act : la moitié du héros couverte × gain 2 = part 1
	var t := HeroOcclusion.enemy_fade_target(3.5, 5.0, 0.5, CFG)
	# Assert
	assert_float(t).is_equal_approx(0.6, 0.0001)


func test_partial_cover_gives_partial_transparency() -> void:
	# Arrange / Act : 20 % couverts × gain 2 = 40 % de 0,6
	var t := HeroOcclusion.enemy_fade_target(3.5, 5.0, 0.2, CFG)
	# Assert
	assert_float(t).is_equal_approx(0.24, 0.0001)


func test_enemy_right_in_front_of_the_lens_fades_even_without_covering_the_hero() -> void:
	# Arrange / Act : à 1,5 m de l'objectif (sous le seuil « entièrement » de 2 m), ne recouvre pas le héros
	var near := HeroOcclusion.enemy_fade_target(1.5, 5.0, 0.0, CFG)
	var mid := HeroOcclusion.enemy_fade_target(2.5, 5.0, 0.0, CFG)
	var far := HeroOcclusion.enemy_fade_target(3.5, 5.0, 0.0, CFG)
	# Assert
	assert_float(near).is_equal_approx(0.6, 0.0001)
	assert_float(mid).is_between(0.01, 0.59)
	assert_float(far).is_equal(0.0)


func test_transparency_is_capped_so_an_enemy_never_vanishes() -> void:
	# Arrange
	var cfg := CFG.duplicate()
	cfg["enemy_max_transparency"] = 1.0
	# Act
	var t := HeroOcclusion.enemy_fade_target(1.0, 5.0, 1.0, cfg)
	# Assert
	assert_float(t).is_less_equal(0.95)


func test_coverage_is_the_covered_share_of_the_hero() -> void:
	# Arrange
	var hero := Rect2(100, 100, 50, 100)
	# Act / Assert
	assert_float(HeroOcclusion.coverage(hero, Rect2(100, 100, 50, 50))).is_equal_approx(0.5, 0.0001)
	assert_float(HeroOcclusion.coverage(hero, Rect2(0, 0, 400, 400))).is_equal_approx(1.0, 0.0001)
	assert_float(HeroOcclusion.coverage(hero, Rect2(300, 300, 10, 10))).is_equal(0.0)
	assert_float(HeroOcclusion.coverage(Rect2(), Rect2(0, 0, 400, 400))).is_equal(0.0)


func test_fade_comes_in_faster_than_it_goes() -> void:
	# Arrange / Act : même écart, même durée
	var up := HeroOcclusion.approach(0.0, 1.0, 12.0, 6.0, 0.1)
	var down := 1.0 - HeroOcclusion.approach(1.0, 0.0, 12.0, 6.0, 0.1)
	# Assert
	assert_float(up).is_greater(down)


func test_fade_is_frame_rate_independent() -> void:
	# Arrange
	var at_30 := 0.0
	var at_120 := 0.0
	# Act : une demi-seconde à 30 puis à 120 images par seconde
	for i in 15:
		at_30 = HeroOcclusion.approach(at_30, 0.6, 12.0, 6.0, 1.0 / 30.0)
	for i in 60:
		at_120 = HeroOcclusion.approach(at_120, 0.6, 12.0, 6.0, 1.0 / 120.0)
	# Assert
	assert_float(at_30).is_equal_approx(at_120, 0.0001)


func test_decor_hole_is_centred_on_the_hero_and_sized_from_it() -> void:
	# Arrange : héros de 180 px de haut au centre d'un écran 1600 × 900, à 5,4 m
	var rect := Rect2(770, 360, 60, 180)
	# Act
	var p := HeroOcclusion.cutout_params(rect, Vector2(1600, 900), 5.4, 1.0, CFG)
	# Assert : centre (0,5 ; 0,5), rayon = 90 px × 1,5 / 900 = 0,15
	assert_vector(Vector2(p[0].x, p[0].y)).is_equal_approx(Vector2(0.5, 0.5), Vector2(0.0001, 0.0001))
	assert_float(p[0].z).is_equal_approx(5.4, 0.0001)
	assert_float(p[0].w).is_equal(1.0)
	assert_float(p[1].x).is_equal_approx(0.15, 0.0001)
	assert_float(p[1].z).is_equal_approx(0.7, 0.0001)


func test_decor_hole_radius_is_bounded() -> void:
	# Arrange : héros minuscule (au loin) puis immense (collé à la caméra)
	var tiny := HeroOcclusion.cutout_params(Rect2(800, 450, 2, 6), Vector2(1600, 900), 30.0, 1.0, CFG)
	var huge := HeroOcclusion.cutout_params(Rect2(0, 0, 900, 900), Vector2(1600, 900), 0.5, 1.0, CFG)
	# Assert
	assert_float(tiny[1].x).is_equal_approx(0.05, 0.0001)
	assert_float(huge[1].x).is_equal_approx(0.3, 0.0001)


func test_decor_materials_cut_around_the_hero_and_floors_do_not() -> void:
	# Arrange / Act / Assert : chaque matériau du décor inclut le trou et l'appelle en tête de fragment()
	for path: String in DECOR_SHADERS:
		var code := (load(path) as Shader).code
		assert_str(code).contains("occlusion_cutout.gdshaderinc")
		assert_str(code).contains("if (occlusion_cut(")
	for path: String in FLOOR_SHADERS:
		assert_str((load(path) as Shader).code).not_contains("occlusion_cut")


func test_shader_globals_are_declared_by_the_project() -> void:
	# Arrange / Act / Assert : sans eux, les matériaux du décor ne compilent pas
	for g in ["occl_hero", "occl_shape", "occl_cam", "occl_near"]:
		assert_bool(ProjectSettings.has_setting("shader_globals/" + g)).is_true()


func test_settings_are_in_the_data_and_on_by_default() -> void:
	# Arrange / Act
	var o: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["occlusion"]
	# Assert
	assert_bool(bool(o["enabled"])).is_true()
	assert_bool(bool(o["enemies"])).is_true()
	assert_bool(bool(o["decor"])).is_true()
	assert_bool(bool(o["include_bosses"])).is_false()
	assert_float(float(o["enemy_max_transparency"])).is_between(0.3, 0.8)


## Maillage d'essai à une surface, matériau standard opaque en surcharge (comme `PaintedLook.stylize`).
func _mesh() -> MeshInstance3D:
	var mi: MeshInstance3D = auto_free(MeshInstance3D.new())
	mi.mesh = BoxMesh.new()
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.6, 0.5, 0.4, 1.0)
	mi.set_surface_override_material(0, m)
	return mi


func test_prepass_fade_blends_only_the_front_surface() -> void:
	# Arrange : rendu AAA du 2026-12-07, l'ennemi devant le héros ne devient plus un corps de « verre »
	var mi := _mesh()
	var m := mi.get_surface_override_material(0) as StandardMaterial3D
	# Act
	HeroOcclusion.set_material_fade(mi, 0.6, "prepass")
	# Assert : pas de translucidité par instance (toutes les faces), profondeur écrite d'abord, 60 % effacé
	assert_float(mi.transparency).is_equal(0.0)
	assert_int(m.transparency).is_equal(BaseMaterial3D.TRANSPARENCY_ALPHA_DEPTH_PRE_PASS)
	assert_float(m.albedo_color.a).is_equal_approx(0.4, 0.001)
	assert_float(HeroOcclusion.mesh_fade(mi)).is_equal_approx(0.6, 0.001)


func test_fade_back_to_zero_restores_the_original_material() -> void:
	# Arrange
	var mi := _mesh()
	var m := mi.get_surface_override_material(0) as StandardMaterial3D
	HeroOcclusion.set_material_fade(mi, 0.6, "dither")
	assert_int(m.transparency).is_equal(BaseMaterial3D.TRANSPARENCY_ALPHA_HASH)
	# Act
	HeroOcclusion.set_material_fade(mi, 0.0)
	# Assert
	assert_int(m.transparency).is_equal(BaseMaterial3D.TRANSPARENCY_DISABLED)
	assert_float(m.albedo_color.a).is_equal(1.0)
	assert_float(HeroOcclusion.mesh_fade(mi)).is_equal(0.0)
	assert_bool(m.has_meta(&"occl_mode")).is_false()


func test_fade_mode_in_the_data_is_prepass() -> void:
	# Arrange / Act
	var o: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["occlusion"]
	# Assert
	assert_str(str(o.get("enemy_fade_mode", ""))).is_equal("prepass")


# --- Qui est « devant » le héros (audit AAA 2026-12-09, constat 3c) -------------------------------------------------

func test_wide_enemy_hugging_the_hero_counts_as_in_front() -> void:
	# Arrange / Act : Tank d'1 m de demi-largeur, centre 0,2 m derrière le héros, face avant 0,9 m devant lui
	var front := HeroOcclusion.is_occluder(4.1, 5.2, 5.0, {"enemy_depth_margin_m": 0.4, "enemy_center_behind_m": 0.5})
	# Assert
	assert_bool(front).is_true()


func test_enemy_whose_centre_is_well_behind_the_hero_is_not_in_front() -> void:
	# Arrange / Act : grande boîte dont le coin avant déborde, mais centre 0,8 m derrière le héros
	var front := HeroOcclusion.is_occluder(4.0, 5.8, 5.0, {"enemy_depth_margin_m": 0.4, "enemy_center_behind_m": 0.5})
	# Assert
	assert_bool(front).is_false()


func test_enemy_level_with_the_hero_is_not_in_front() -> void:
	# Arrange / Act : face avant dans la marge de 0,4 m
	var front := HeroOcclusion.is_occluder(4.7, 5.3, 5.0, {"enemy_depth_margin_m": 0.4, "enemy_center_behind_m": 0.5})
	# Assert
	assert_bool(front).is_false()


func test_enemy_behind_the_lens_is_never_in_front() -> void:
	# Arrange / Act : coin derrière la caméra (profondeur négative)
	var front := HeroOcclusion.is_occluder(-0.2, 1.0, 5.0, {"enemy_depth_margin_m": 0.4, "enemy_center_behind_m": 0.5})
	# Assert
	assert_bool(front).is_false()


func test_enemy_winding_up_fades_less_so_its_attack_reads() -> void:
	# Arrange
	var cfg := CFG.duplicate()
	cfg["windup_max_transparency"] = 0.3
	# Act : même ennemi, couvrant la moitié du héros, au repos puis en préparation
	var idle := HeroOcclusion.enemy_fade_target(3.5, 5.0, 0.5, cfg)
	var winding := HeroOcclusion.enemy_fade_target(3.5, 5.0, 0.5, cfg, true)
	# Assert
	assert_float(idle).is_equal_approx(0.6, 0.0001)
	assert_float(winding).is_equal_approx(0.3, 0.0001)


func test_fade_keeps_the_windup_rim_pass_untouched() -> void:
	# Arrange : liseré de préparation posé en passe suivante (`rim_flash`)
	var mi := _mesh()
	var m := mi.get_surface_override_material(0) as StandardMaterial3D
	var rim := ShaderMaterial.new()
	rim.shader = load("res://assets/shaders/rim_flash.gdshader")
	rim.set_shader_parameter("strength", 1.2)
	m.next_pass = rim
	# Act
	HeroOcclusion.set_material_fade(mi, 0.65, "prepass")
	# Assert : la passe additive reste à pleine force, seul le corps s'efface
	assert_object(m.next_pass).is_same(rim)
	assert_float(float(rim.get_shader_parameter("strength"))).is_equal_approx(1.2, 0.0001)
	assert_float(m.albedo_color.a).is_equal_approx(0.35, 0.001)


func test_occlusion_settings_name_who_is_in_front() -> void:
	# Arrange / Act
	var o: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["occlusion"]
	# Assert
	assert_float(float(o["enemy_center_behind_m"])).is_between(0.0, 1.5)
	assert_float(float(o["windup_max_transparency"])).is_between(0.2, float(o["enemy_max_transparency"]))


# --- Scan en scène : seul le héros local compte (coop : chaque joueur dégage son propre héros) ---------------------

## Ennemi d'essai : corps `Body` avec une boîte de `size` m (matériau standard propre), dans le groupe `enemy`.
func _enemy(parent: Node3D, at: Vector3, size: Vector3) -> Node3D:
	var en: Node3D = Node3D.new()
	var body := Node3D.new()
	body.name = "Body"
	en.add_child(body)
	var mi := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mi.mesh = box
	mi.position = Vector3(0.0, size.y * 0.5, 0.0)
	mi.set_surface_override_material(0, StandardMaterial3D.new())
	body.add_child(mi)
	parent.add_child(en)
	en.global_position = at
	en.add_to_group(&"enemy")
	return en


## Scène : caméra à 10 m derrière le héros (regard vers -Z), héros à l'origine. Renvoie [racine, caméra, héros].
func _stage() -> Array:
	var root: Node3D = auto_free(Node3D.new())
	add_child(root)
	var cam := Camera3D.new()
	root.add_child(cam)
	cam.global_position = Vector3(0.0, 2.0, 10.0)
	cam.look_at(Vector3(0.0, 1.0, 0.0))
	var hero := Node3D.new()
	root.add_child(hero)
	return [root, cam, hero]


## Un scan puis une seconde de lissage, comme `hero_readability.gd`.
func _scan_and_settle(occl: RefCounted, cam: Camera3D, hero: Node3D, enemies: Array) -> void:
	var cfg := {"enemies": true, "decor": false, "enemy_depth_margin_m": 0.4, "enemy_center_behind_m": 0.5,
		"enemy_max_transparency": 0.65, "coverage_gain": 2.5, "enemy_near_camera_m": [0.0, 0.0], "fade_in_k": 12.0,
		"fade_out_k": 6.0}
	var rect := Rect2(cam.unproject_position(hero.global_position + Vector3(-0.45, 1.9, 0.0)), Vector2.ZERO) \
		.expand(cam.unproject_position(hero.global_position + Vector3(0.45, 0.0, 0.0)))
	occl.call("scan", cam, hero, rect, enemies, cfg)
	for i in 60:
		occl.call("tick", cam, hero, rect, 1.0 / 60.0)


func test_scan_fades_a_wide_enemy_hugging_the_hero_from_the_camera_side() -> void:
	# Arrange : Tank de 2 m de large, centre 0,2 m derrière le héros (l'ancien test du centre le laissait opaque)
	var s := _stage()
	var tank := _enemy(s[0], Vector3(0.0, 0.0, -0.2), Vector3(2.0, 2.0, 2.0))
	var occl: RefCounted = HeroOcclusion.new()
	# Act
	_scan_and_settle(occl, s[1], s[2], [tank])
	# Assert
	assert_float(float(occl.call("enemy_transparency", tank))).is_greater(0.5)
	occl.call("release")


func test_scan_leaves_enemies_behind_the_local_hero_opaque_even_in_front_of_an_ally() -> void:
	# Arrange : un allié 6 m plus loin ; un ennemi entre l'allié et le héros local, donc derrière ce dernier
	var s := _stage()
	var ally := Node3D.new()
	(s[0] as Node3D).add_child(ally)
	ally.global_position = Vector3(0.0, 0.0, -6.0)
	var between := _enemy(s[0], Vector3(0.0, 0.0, -3.0), Vector3(1.0, 2.0, 1.0))
	var front := _enemy(s[0], Vector3(0.3, 0.0, 3.0), Vector3(1.0, 2.0, 1.0))
	var occl: RefCounted = HeroOcclusion.new()
	# Act : le scan de CE client ne regarde que son héros local
	_scan_and_settle(occl, s[1], s[2], [between, front])
	# Assert : seul l'ennemi devant le héros local s'efface
	assert_float(float(occl.call("enemy_transparency", between))).is_equal(0.0)
	assert_float(float(occl.call("enemy_transparency", front))).is_greater(0.3)
	occl.call("release")


## Audit des ondes 2026-12-13, P1-22 : un boss reste opaque, sauf si la caméra est entrée dans son volume
## (grands polygones noirs plein écran pendant le combat contre le Grand Recycleur)
func test_boss_fades_only_when_the_camera_is_inside_its_volume() -> void:
	var box := AABB(Vector3(-3.0, 0.0, -3.0), Vector3(6.0, 8.0, 6.0))
	var cfg := {"boss_inside_pad_m": 0.4, "boss_inside_transparency": 0.75}
	assert_float(HeroOcclusion.boss_inside_target(Vector3(0.0, 3.0, 3.2), box, cfg)).is_equal_approx(0.75, 0.001)
	assert_float(HeroOcclusion.boss_inside_target(Vector3(0.0, 3.0, 5.0), box, cfg)).is_equal(0.0)
	assert_float(HeroOcclusion.boss_inside_target(Vector3.ZERO, AABB(), cfg)).is_equal(0.0)
