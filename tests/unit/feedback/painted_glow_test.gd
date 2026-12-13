extends GdUnitTestSuite
## Rendu « peint » des héros : détails lumineux portés par une texture d'émission (fissures du Fantassin) et
## réglages de rendu lus dans le bloc `look` des données du héros.

const PaintedLook := preload("res://src/core/painted_look.gd")
const GameData := preload("res://src/core/game_data.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

const GLOW := 1.7
const REST_ENERGY := 1.4
const LOOK_KEYS := ["outline", "rim", "rim_tint", "brightness", "glow", "saturation", "roughness_scale", "metallic_scale",
	"accent_energy", "key_energy"]
## Clés non numériques vérifiées par `tests/unit/player/heros_eclairage_test.gd` (diffusion, lueurs de pièces).
const LOOK_OTHER := ["diffuse", "glow_lights"]
## Clés de couleur du bloc `look` (audit AAA constat 5 : liseré d'accent, teinte commune) : couleurs hex.
const LOOK_COLORS := ["accent", "tint"]
## Clés qui peuvent valoir 0 (liseré à la couleur de la lumière).
const LOOK_ZERO_OK := ["rim_tint"]


func _mesh_with(mat: StandardMaterial3D) -> Node3D:
	var root: Node3D = auto_free(Node3D.new())
	var mi := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.material = mat
	mi.mesh = box
	root.add_child(mi)
	return root


func _glow_material() -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.emission_enabled = true
	mat.emission = Color.WHITE
	mat.emission_energy_multiplier = REST_ENERGY
	mat.emission_texture = ImageTexture.create_from_image(Image.create(2, 2, false, Image.FORMAT_RGB8))
	return mat


func test_painted_glow_lights_only_the_texture() -> void:
	var mats := PaintedLook.stylize(_mesh_with(_glow_material()), {"outline": 0.01, "glow": GLOW})
	assert_int(mats.size()).is_equal(1)
	var mat: BaseMaterial3D = mats[0]
	assert_bool(mat.emission == Color.BLACK).is_true()
	assert_int(mat.emission_operator).is_equal(BaseMaterial3D.EMISSION_OP_ADD)
	assert_float(mat.emission_energy_multiplier).is_equal_approx(REST_ENERGY * GLOW, 0.001)
	assert_float(float(mat.get_meta(PaintedLook.GLOW_META))).is_equal_approx(REST_ENERGY * GLOW, 0.001)


func test_flash_on_painted_glow_never_drops_below_rest_energy() -> void:
	var root := _mesh_with(_glow_material())
	add_child(root)
	var mats := PaintedLook.stylize(root, {"glow": GLOW})
	PaintedLook.flash(root, mats, Color.RED, 0.05, 0.5)
	var mat: BaseMaterial3D = mats[0]
	assert_bool(mat.emission == Color.RED).is_true()
	assert_float(mat.emission_energy_multiplier).is_equal_approx(REST_ENERGY * GLOW, 0.001)
	remove_child(root)


func test_plain_material_still_flashes_from_dark() -> void:
	var root := _mesh_with(StandardMaterial3D.new())
	add_child(root)
	var mats := PaintedLook.stylize(root, {})
	assert_bool(mats[0].has_meta(PaintedLook.GLOW_META)).is_false()
	assert_float(mats[0].emission_energy_multiplier).is_equal(0.0)
	PaintedLook.flash(root, mats, Color.RED, 0.05, 2.5)
	assert_float(mats[0].emission_energy_multiplier).is_equal(2.5)
	remove_child(root)


func test_look_options_override_defaults_and_skip_notes() -> void:
	var out := PaintedLook.look_options({"outline": 0.009, "rim": 0.38}, {"_doc": "note", "outline": 0.006, "glow": GLOW})
	assert_dict(out).is_equal({"outline": 0.006, "rim": 0.38, "glow": GLOW})


func test_hero_look_blocks_only_use_known_positive_numbers() -> void:
	for id: String in Roster.IDS:
		var look: Dictionary = GameData.load_json("res://assets/data/heroes/%s.json" % id).get("look", {})
		for key: String in look:
			if key.begins_with("_") or LOOK_OTHER.has(key):
				continue
			if LOOK_COLORS.has(key):
				assert_bool(Color.html_is_valid(str(look[key]))).override_failure_message("%s : %s" % [id, key]).is_true()
				continue
			assert_bool(LOOK_KEYS.has(key)).override_failure_message("%s : clé de rendu inconnue « %s »" % [id, key]).is_true()
			if LOOK_ZERO_OK.has(key):
				assert_float(float(look[key])).is_greater_equal(0.0)
			else:
				assert_float(float(look[key])).is_greater(0.0)


## Régression (2026-11-13) : la coque de contour traversait les maillages des héros et dessinait des zones noires.
## Rendu peint façon LoL voulu par Juan David : ni contour, ni aplats toon, même si l'option `outline` est demandée.
func test_stylize_with_outline_option_adds_no_outline_and_no_painted_shading() -> void:
	# Arrange
	var mat := StandardMaterial3D.new()
	# Act
	PaintedLook.stylize_material(mat, {"outline": 0.02})
	# Assert
	assert_object(mat.next_pass).is_null()
	assert_int(mat.diffuse_mode).is_not_equal(BaseMaterial3D.DIFFUSE_TOON)
	assert_int(mat.specular_mode).is_not_equal(BaseMaterial3D.SPECULAR_TOON)


func test_stylize_removes_an_inherited_outline_pass() -> void:
	# Arrange
	var mat := StandardMaterial3D.new()
	mat.next_pass = ShaderMaterial.new()
	# Act
	PaintedLook.stylize_material(mat, {})
	# Assert
	assert_object(mat.next_pass).is_null()
