extends GdUnitTestSuite
## Physique de la lumière sur les personnages (retour de Juan David, 2026-12-12 : héros, ennemis et boss « en aplats »,
## sans ombre sur eux, pas en raccord avec l'ambiance ; « de la physique de lumière, pas une règle de code »).
## Vérifié : aucune lumière qui suit la caméra ou le héros à La Fonderie, ombres des lumières locales, rebond SDFGI,
## ambiance du ciel ; lumières propres au héros coupées ; diffusion physique par défaut ; tri des lumières locales.

const GameData := preload("res://src/core/game_data.gd")
const ArenaLook := preload("res://src/levels/arena/arena_look.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")


func _painted() -> Dictionary:
	return GameData.get_domain("arena_fonderie")["lighting_peint"]


func test_fonderie_sans_lumiere_qui_suit_la_camera() -> void:
	var c := _painted()
	for key: String in ["fill_energy", "rim_energy", "hero_light_energy"]:
		assert_float(float(c.get(key, 1.0))).override_failure_message("%s doit être 0" % key).is_equal(0.0)


func test_fonderie_ombres_locales_sdfgi_et_ciel() -> void:
	var p: Dictionary = _painted().get("physique", {})
	assert_bool(bool(p.get("local_shadows", false))).is_true()
	assert_bool(bool(p.get("sdfgi", false))).is_true()
	assert_str(str(p.get("ambient_source", ""))).is_equal("sky")


func test_lumieres_propres_au_heros_coupees() -> void:
	var fb := GameData.get_domain("feedback")
	assert_bool(bool((fb["hero_key_light"] as Dictionary).get("enabled", true))).is_false()
	assert_bool(bool((fb["hero_accent"] as Dictionary).get("enabled", true))).is_false()


func test_diffusion_physique_par_defaut() -> void:
	var mat := StandardMaterial3D.new()
	PaintedLook.stylize_material(mat, {})
	assert_int(mat.diffuse_mode).is_equal(BaseMaterial3D.DIFFUSE_BURLEY)


func test_lumieres_locales_sans_celles_des_personnages() -> void:
	var root: Node3D = auto_free(Node3D.new())
	var feu := OmniLight3D.new()
	feu.light_energy = 6.0
	root.add_child(feu)
	var faible := OmniLight3D.new()
	faible.light_energy = 0.5
	root.add_child(faible)
	var soleil := DirectionalLight3D.new()
	soleil.light_energy = 2.0
	root.add_child(soleil)
	var hero := Node3D.new()
	hero.add_to_group("player")
	root.add_child(hero)
	var lueur := OmniLight3D.new()
	lueur.light_energy = 3.0
	hero.add_child(lueur)
	var found := ArenaLook.local_lights(root, 1.5)
	assert_int(found.size()).is_equal(1)
	assert_object(found[0]).is_same(feu)
