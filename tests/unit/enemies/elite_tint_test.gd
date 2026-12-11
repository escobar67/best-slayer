extends GdUnitTestSuite
## Couvre : audit point 16 (Haute) — un Élite garde la teinte de son type (bible artistique §4 : le rouge est réservé
## au corps à corps) ; il est signalé par sa taille et un liseré neutre (enemies.json > elite > visual).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const EnemyVariety := preload("res://src/vfx/enemy_variety.gd")

const RANGED_SCENE := "res://src/gameplay/enemies/enemy_ranged.tscn"

var _visual := {}


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(16)
	var cfg := GameData.load_json("res://assets/data/enemies.json")
	_visual = (cfg.get("elite", {}) as Dictionary).get("visual", {})


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _spawn(scene: String, elite: bool) -> Node3D:
	var e: Node3D = auto_free((load(scene) as PackedScene).instantiate())
	e.set("is_elite", elite)
	e.set("affix", "blinde" if elite else "")
	e.set("health_multiplier", 1.0)
	add_child(e)
	return e


func test_elite_tireur_keeps_type_tint_and_is_not_red() -> void:
	var normal := _spawn(RANGED_SCENE, false)
	var elite := _spawn(RANGED_SCENE, true)
	var base_n: Color = normal.get("_base_color")
	var base_e: Color = elite.get("_base_color")
	# Même teinte de corps que le Tireur normal (vert acide), pas virée au rouge
	assert_bool(base_e.is_equal_approx(base_n)).is_true()
	assert_bool(base_e.r > base_e.g).is_false()
	var mat_e: StandardMaterial3D = elite.get("_mat")
	assert_bool(mat_e.albedo_color.is_equal_approx(base_n)).is_true()
	# Modèle 3D : même albédo que le Tireur normal (pas de voile rosé)
	var mats_n: Array = normal.get("_model_mats")
	var mats_e: Array = elite.get("_model_mats")
	assert_int(mats_e.size()).is_equal(mats_n.size())
	# Le Tireur normal porte une variante de matière tirée de son instance (feedback.json > crowd_variety > looks,
	# PR 362) : on la retire avant de comparer, sinon le test dépend de l'ordre des suites (ids d'instance).
	var tint: Color = EnemyVariety.look(CrowdVariety.config(GameData.get_domain("feedback")), normal.get_instance_id(),
			"tireur")["tint"]
	for i in mats_e.size():
		var a_n: Color = (mats_n[i] as BaseMaterial3D).albedo_color
		var base := Color(a_n.r / maxf(tint.r, 0.001), a_n.g / maxf(tint.g, 0.001), a_n.b / maxf(tint.b, 0.001), a_n.a)
		var a_e: Color = (mats_e[i] as BaseMaterial3D).albedo_color
		assert_bool(a_e.is_equal_approx(base)).is_true()


func test_elite_is_marked_by_neutral_rim_from_data() -> void:
	assert_bool(_visual.is_empty()).is_false()
	var elite := _spawn(RANGED_SCENE, true)
	var mat_e: StandardMaterial3D = elite.get("_mat")
	assert_bool(mat_e.rim_enabled).is_true()
	assert_float(mat_e.rim).is_equal_approx(float(_visual.get("rim", -1.0)), 0.0001)
	assert_float(mat_e.rim_tint).is_equal_approx(float(_visual.get("rim_tint", -1.0)), 0.0001)
	for m: BaseMaterial3D in elite.get("_model_mats"):
		assert_float(m.rim).is_equal_approx(float(_visual.get("rim", -1.0)), 0.0001)
		assert_float(m.rim_tint).is_equal_approx(float(_visual.get("rim_tint", -1.0)), 0.0001)
