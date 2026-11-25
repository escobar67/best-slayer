extends GdUnitTestSuite
## Attaques AAA de Demain-9 (2026-11-25, revue des 4 héros, GDD feedback-et-juice § Force de frappe et sons) : chaque
## coup trace une lame de temps EN VOLUME suivie de ses échos, coup chargé en lance, traîne en tube sur les pas ;
## rendu « peint » toujours disponible. Présentation seulement : ces tests verrouillent les formes et les bascules.

const DemainFx := preload("res://src/vfx/demain_fx.gd")
const GameData := preload("res://src/core/game_data.gd")

var _root: Node3D
var _saved_domain := {}


func before_test() -> void:
	_saved_domain = GameData.get_domain("hero_demain_9")
	_root = auto_free(Node3D.new())
	add_child(_root)


func after_test() -> void:
	GameData._domains["hero_demain_9"] = _saved_domain


## Lames longues (1 s) pour compter les échos sans que la première ait déjà disparu.
func _long_blades() -> void:
	var d: Dictionary = GameData.get_domain("hero_demain_9").duplicate(true)
	((d["vfx"] as Dictionary)["aaa"]["kick"] as Dictionary)["life_s"] = 1.0
	GameData._domains["hero_demain_9"] = d


func _volumes() -> int:
	var n := 0
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		var m := (c as MeshInstance3D).mesh
		if m != null and m.get_class() == "ArrayMesh" and (c as MeshInstance3D).material_override is ShaderMaterial \
				and ((c as MeshInstance3D).material_override as ShaderMaterial).shader == DemainFx.VOLUME_SHADER:
			n += 1
	return n


func test_default_style_is_aaa() -> void:
	assert_str(str(GameData.get_domain("hero_demain_9")["vfx"].get("style", ""))).is_equal("aaa")
	assert_bool(DemainFx.aaa()).is_true()


func test_kick_draws_a_volume_blade_then_its_echoes() -> void:
	_long_blades()
	# Act : 2e coup du combo (deux échos)
	DemainFx.kick(_root, null, Vector3.UP, Vector3.FORWARD, 1.0, 1, false)
	# Assert : une lame en volume tout de suite, ses échos arrivent ensuite
	assert_int(_volumes()).is_equal(1)
	await get_tree().create_timer(0.17).timeout
	assert_int(_volumes()).is_greater_equal(2)


func test_finisher_has_one_more_echo_than_a_normal_kick() -> void:
	_long_blades()
	var k: Dictionary = (GameData.get_domain("hero_demain_9")["vfx"]["aaa"] as Dictionary)["kick"]
	DemainFx.kick(_root, null, Vector3.UP, Vector3.FORWARD, 1.0, 2, true)
	await get_tree().create_timer(float(k["echo_gap_s"]) * (float(k["echoes"]) + 1.0) + 0.03).timeout
	assert_int(_volumes()).is_equal(int(k["echoes"]) + 2)


func test_charged_kick_becomes_a_lance_along_the_strike() -> void:
	DemainFx.kick(_root, null, Vector3.UP, Vector3.FORWARD, 1.0, 0, false, "charge")
	await get_tree().create_timer(0.05).timeout
	assert_int(_volumes()).is_greater_equal(1)
	var longest := 0.0
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		var m := (c as MeshInstance3D).mesh
		if m != null and m.get_class() == "ArrayMesh":
			longest = maxf(longest, m.get_aabb().size.z)
	assert_float(longest).is_greater(2.0)


func test_step_attaches_a_tube_trail_to_her() -> void:
	var body: Node3D = auto_free(Node3D.new())
	_root.add_child(body)
	DemainFx.step(_root, body, Vector3.ZERO, Vector3(0, 0, -3))
	var trails := 0
	for c in body.get_children():
		if c.get_script() == DemainFx.FxTrail:
			trails += 1
	assert_int(trails).is_equal(1)


func test_painted_style_keeps_the_old_speed_lines() -> void:
	var d: Dictionary = GameData.get_domain("hero_demain_9").duplicate(true)
	(d["vfx"] as Dictionary)["style"] = "peint"
	GameData._domains["hero_demain_9"] = d
	DemainFx.kick(_root, null, Vector3.UP, Vector3.FORWARD, 1.0, 1, false)
	assert_int(_volumes()).is_equal(0)
