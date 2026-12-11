extends GdUnitTestSuite
## Retour de Juan David (2026-12-10) : « les personnages ne sont pas du tout affectés par la lumière des arènes, ils
## n'ont pas d'ombre sur eux-mêmes » ; « la lumière de l'épée du Fantassin pourrait se refléter très légèrement sur lui
## et faire un tout petit peu de lumière au sol ; pareil pour les 2 gemmes de Brèche ; pas un lampadaire ».
## 1) Relief : les héros quittent le Lambert enveloppé (la lumière faisait le tour des formes rugueuses : pas de côté à
##    l'ombre) pour Burley (`look > diffuse`).
## 2) Lueurs de repos : lame du Fantassin et gemmes des remparts de Brèche portent une petite OmniLight3D sans ombre,
##    bornée (`GLOW_ENERGY_MAX`, `GLOW_RANGE_MAX`) pour rester une lueur.

const GameData := preload("res://src/core/game_data.gd")
const Toon := preload("res://src/core/toon.gd")
const HeroGlowLight := preload("res://src/vfx/hero_glow_light.gd")
const HeroKeyLight := preload("res://src/vfx/hero_key_light.gd")
const HeroAccent := preload("res://src/vfx/hero_accent.gd")
const HEROES := ["fantassin", "breche", "severe", "demain_9"]
## Une lueur, pas un lampadaire : énergie et portée maximales d'une lumière de pièce.
const GLOW_ENERGY_MAX := 0.8
const GLOW_RANGE_MAX := 2.5


func test_diffuse_mode_lit_l_option() -> void:
	assert_int(Toon.diffuse_mode({})).is_equal(BaseMaterial3D.DIFFUSE_LAMBERT_WRAP)
	assert_int(Toon.diffuse_mode({"diffuse": "burley"})).is_equal(BaseMaterial3D.DIFFUSE_BURLEY)
	assert_int(Toon.diffuse_mode({"diffuse": "lambert"})).is_equal(BaseMaterial3D.DIFFUSE_LAMBERT)


func test_stylize_material_applique_burley() -> void:
	var mat := StandardMaterial3D.new()
	Toon.stylize_material(mat, {"diffuse": "burley"})
	assert_int(mat.diffuse_mode).is_equal(BaseMaterial3D.DIFFUSE_BURLEY)


func test_les_quatre_heros_ont_du_relief() -> void:
	for id: String in HEROES:
		var look: Dictionary = GameData.get_domain("hero_%s" % id).get("look", {})
		assert_str(str(look.get("diffuse", "wrap"))).override_failure_message(
			"%s : diffusion « %s », le Lambert enveloppé aplatit le héros" % [id, look.get("diffuse", "wrap")]) \
			.is_equal("burley")


func test_lueurs_de_la_lame_et_des_gemmes_restent_legeres() -> void:
	for id: String in ["fantassin", "breche"]:
		var lights := HeroGlowLight.entries(GameData.get_domain("hero_%s" % id).get("look", {}))
		assert_bool(lights.is_empty()).override_failure_message("%s : pas de lueur de pièce" % id).is_false()
		for e in lights:
			assert_float(float(e["energy"])).is_less_equal(GLOW_ENERGY_MAX)
			assert_float(float(e.get("range", 1.6))).is_less_equal(GLOW_RANGE_MAX)


func test_entries_ecarte_les_entrees_invalides() -> void:
	var look := {"glow_lights": [
		{"node": "Epee", "energy": 0.3, "color": "#40F2D9"},
		{"node": "", "energy": 0.3, "color": "#40F2D9"},
		{"node": "Epee", "energy": 0.0, "color": "#40F2D9"},
		{"node": "Epee", "energy": 0.3, "color": "pas une couleur"},
	]}
	assert_int(HeroGlowLight.entries(look).size()).is_equal(1)
	assert_int(HeroGlowLight.entries({}).size()).is_equal(0)


func test_install_pose_une_lumiere_sans_ombre_au_centre_de_la_piece() -> void:
	# Arrange : une « lame » de 1 m centrée en (0, 0.5, 0)
	var model := auto_free(Node3D.new()) as Node3D
	var blade := MeshInstance3D.new()
	blade.name = "Epee"
	var box := BoxMesh.new()
	box.size = Vector3(0.1, 1.0, 0.05)
	blade.mesh = box
	blade.position = Vector3(0, 0.5, 0)
	model.add_child(blade)
	# Act
	var lights := HeroGlowLight.install(model, {"glow_lights": [
		{"node": "Epee", "energy": 0.3, "color": "#40F2D9", "range": 1.5, "offset": [0, 0.2, 0]}]})
	# Assert
	assert_int(lights.size()).is_equal(1)
	var light := lights[0]
	assert_object(light.get_parent()).is_same(blade)
	assert_bool(light.shadow_enabled).is_false()
	assert_float(light.light_energy).is_equal_approx(0.3, 0.001)
	assert_vector(light.position).is_equal_approx(Vector3(0, 0.2, 0), Vector3.ONE * 0.001)
	# Une seconde pose n'en ajoute pas une deuxième
	assert_int(HeroGlowLight.install(model, {"glow_lights": [
		{"node": "Epee", "energy": 0.3, "color": "#40F2D9"}]}).size()).is_equal(0)


## 3) Ombres sur soi : un projecteur à ombre fine suit le héros dans l'axe du soleil, n'éclaire et n'ombre que lui.
func test_key_direction_releve_un_soleil_rasant() -> void:
	# Arrange : soleil presque horizontal (5° sous l'horizon), vers +X
	var sun := Vector3(cos(deg_to_rad(5.0)), -sin(deg_to_rad(5.0)), 0.0)
	# Act
	var dir := HeroKeyLight.key_direction(sun, 35.0)
	# Assert : même cap, plongée relevée à 35°
	assert_float(dir.length()).is_equal_approx(1.0, 0.001)
	assert_float(-dir.y).is_equal_approx(sin(deg_to_rad(35.0)), 0.001)
	assert_float(dir.x).is_greater(0.0)
	assert_float(absf(dir.z)).is_less(0.001)


func test_key_direction_garde_un_soleil_haut() -> void:
	var sun := Vector3(0.0, -sin(deg_to_rad(60.0)), -cos(deg_to_rad(60.0)))
	assert_vector(HeroKeyLight.key_direction(sun, 35.0)).is_equal_approx(sun, Vector3.ONE * 0.001)


func test_lumiere_principale_active_pour_les_heros() -> void:
	var shared := HeroKeyLight.shared_config()
	for id: String in HEROES:
		var c := HeroKeyLight.config(shared, GameData.get_domain("hero_%s" % id).get("look", {}))
		assert_bool(HeroKeyLight.active(c)).override_failure_message("%s : pas de lumière principale" % id).is_true()


func test_lumiere_principale_n_eclaire_que_le_heros_avec_ombres() -> void:
	# Arrange
	var hero := auto_free(Node3D.new()) as Node3D
	var model := Node3D.new()
	var body := MeshInstance3D.new()
	body.mesh = BoxMesh.new()
	model.add_child(body)
	hero.add_child(model)
	# Act
	var node := HeroKeyLight.install(hero, model, {})
	# Assert
	assert_object(node).is_not_null()
	var light := node.get("light") as SpotLight3D
	var mask := HeroAccent.layer_mask(HeroAccent.shared_config())
	assert_bool(light.shadow_enabled).is_true()
	assert_int(light.light_cull_mask).is_equal(mask)
	assert_int(light.shadow_caster_mask).is_equal(mask)
	assert_int(body.layers & mask).is_equal(mask)


func test_camera_direction_vient_du_cote_de_la_camera_en_plongee() -> void:
	# Arrange : caméra qui regarde vers -Z
	var forward := Vector3(0.0, -0.4, -1.0)
	# Act
	var dir := HeroKeyLight.camera_direction(forward, 45.0, 45.0)
	# Assert : la lumière part vers l'avant de la caméra (elle vient de son côté), plonge de 45°, décalée sur le côté
	assert_float(dir.length()).is_equal_approx(1.0, 0.001)
	assert_float(dir.z).is_less(0.0)
	assert_float(-dir.y).is_equal_approx(sin(deg_to_rad(45.0)), 0.001)
	assert_float(absf(dir.x)).is_greater(0.3)


## Retour de Juan David (2026-12-11) : « les personnages apparaissent lumineux, on dirait qu'ils produisent de la
## lumière ». Mesure caméra de jeu (`tools/qa/mesure_eclat_heros.gd`) : lumière principale 3,5 et liseré 5,0 rendaient
## le héros 12 à 23 % plus clair que ce que l'arène lui donne. Les lumières qui n'éclairent que le héros restent
## faibles : elles dessinent le relief, l'arène fait la lumière.
const KEY_ENERGY_MAX := 1.0
const ACCENT_ENERGY_MAX := 2.0


func test_lumieres_propres_au_heros_restent_faibles() -> void:
	for id: String in HEROES:
		var look: Dictionary = GameData.get_domain("hero_%s" % id).get("look", {})
		var key := float(HeroKeyLight.config(HeroKeyLight.shared_config(), look).get("energy", 0.0))
		var accent := float(HeroAccent.config(HeroAccent.shared_config(), look).get("energy", 0.0))
		assert_float(key).override_failure_message("%s : lumière principale %.2f (max %.2f)" % [id, key,
			KEY_ENERGY_MAX]).is_less_equal(KEY_ENERGY_MAX)
		assert_float(accent).override_failure_message("%s : liseré d'accent %.2f (max %.2f)" % [id, accent,
			ACCENT_ENERGY_MAX]).is_less_equal(ACCENT_ENERGY_MAX)
