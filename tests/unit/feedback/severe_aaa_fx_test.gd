extends GdUnitTestSuite
## Attaques AAA de Sévère (2026-11-24, GDD feedback-et-juice § Attaques AAA) : flammes EN VOLUME au lieu de panneaux
## plats, aucun anneau au sol, traînes en tube, rendu « peint » toujours disponible pour comparer. Présentation
## seulement : ces tests verrouillent les formes et les bascules, pas le rendu.

const SevereFx := preload("res://src/vfx/severe_fx.gd")
const GameData := preload("res://src/core/game_data.gd")

var _root: Node3D
var _saved_video := {}
var _saved_domain := {}


func before_test() -> void:
	_saved_video = (Settings.video as Dictionary).duplicate()
	_saved_domain = GameData.get_domain("hero_severe")
	_root = auto_free(Node3D.new())
	add_child(_root)


func after_test() -> void:
	Settings.video = _saved_video
	GameData._domains["hero_severe"] = _saved_domain


## Les données chargées sont en lecture seule : on pose une copie modifiée (leçon du 2026-11-23), remise en place
## après le test.
func _set_style(style: String) -> void:
	var d: Dictionary = GameData.get_domain("hero_severe").duplicate(true)
	(d["vfx"] as Dictionary)["style"] = style
	GameData._domains["hero_severe"] = d


func _meshes(type: String) -> int:
	var n := 0
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		var m := (c as MeshInstance3D).mesh
		if m != null and m.get_class() == type:
			n += 1
	return n


func test_default_style_is_aaa() -> void:
	assert_str(str(GameData.get_domain("hero_severe")["vfx"].get("style", ""))).is_equal("aaa")
	assert_bool(SevereFx.aaa()).is_true()


func test_eruption_raises_solid_flames_and_no_ground_ring() -> void:
	# Act
	SevereFx.eruption(_root, Vector3.ZERO, 3.4)
	await get_tree().create_timer(0.2).timeout
	# Assert : des langues de flamme en volume (ArrayMesh), aucun panneau plat de flamme, aucun anneau
	assert_int(_meshes("ArrayMesh")).is_greater_equal(4)
	assert_int(_meshes("QuadMesh")).is_equal(0)
	assert_int(_meshes("TorusMesh")).is_equal(0)


func test_tongue_keeps_volume_and_frees_itself() -> void:
	# Act
	var t := SevereFx.tongue(_root, Vector3.ZERO, 1.5, 0.3, 0.1)
	# Assert : l'échelle donne la hauteur et l'épaisseur voulues
	assert_object(t).is_not_null()
	assert_float(t.global_basis.y.length()).is_equal_approx(1.5, 0.01)
	assert_float(t.global_basis.x.length()).is_equal_approx(0.3, 0.01)
	await get_tree().create_timer(0.25).timeout
	assert_bool(is_instance_valid(t)).is_false()


func test_bolt_visual_is_a_comet_pointing_backwards_with_a_tube_trail() -> void:
	# Act
	var bolt := SevereFx.bolt_visual(Vector3.FORWARD)
	_root.add_child(bolt)
	# Assert : la pointe de la flamme (+Y local) part vers l'arrière du cap ; la traîne est un enfant
	assert_float(bolt.basis.y.normalized().dot(Vector3.BACK)).is_greater(0.99)
	assert_object(bolt.get_node_or_null("Traine")).is_not_null()


func test_crown_windup_floats_above_her_head() -> void:
	# Act
	SevereFx.crown_windup(_root, Vector3.ZERO, 0.3)
	# Assert : la couronne est un pivot au-dessus d'elle, avec une pointe par réglage
	var k: Dictionary = GameData.get_domain("hero_severe")["vfx"]["aaa"]["crown"]
	var pivot: Node3D = null
	for c in _root.find_children("*", "Node3D", true, false):
		if c.get_child_count() == int(k["spikes"]):
			pivot = c
	assert_object(pivot).is_not_null()
	assert_float(pivot.global_position.y).is_equal_approx(float(k["height"]), 0.01)


func test_split_burst_opens_a_solid_fire_crescent() -> void:
	SevereFx.split_burst(_root, Vector3(0, 1, 0), Vector3.RIGHT)
	assert_int(_meshes("ArrayMesh")).is_greater_equal(2)
	assert_int(_meshes("TorusMesh")).is_equal(0)


func test_painted_style_restores_the_flat_flames() -> void:
	# Arrange
	_set_style("peint")
	# Act
	SevereFx.flame(_root, Vector3.ZERO, 1.0, 0.5, 0.2)
	# Assert : panneau de flamme du 2026-11-22
	assert_bool(SevereFx.aaa()).is_false()
	assert_int(_meshes("QuadMesh")).is_equal(1)


func test_flames_are_capped_to_keep_the_draw_budget() -> void:
	# Arrange
	var cap := int(GameData.get_domain("hero_severe")["vfx"]["aaa"].get("max_tongues", 64))
	# Act : bien plus de flammes que le plafond, toutes vivantes en même temps
	var made := 0
	for i in cap + 20:
		if SevereFx.tongue(_root, Vector3(i * 0.1, 0, 0), 1.0, 0.2, 5.0) != null:
			made += 1
	# Assert : le surplus est omis (budget ADR-0012), pas mis en file
	assert_int(made).is_less_equal(cap)
	assert_int(made).is_greater(0)


func test_fan_release_opens_a_solid_fire_fan_in_front_of_her() -> void:
	# Arrange
	var dirs: Array[Vector3] = [Vector3.FORWARD.rotated(Vector3.UP, 0.4), Vector3.FORWARD, Vector3.FORWARD.rotated(Vector3.UP, -0.4)]
	# Act
	SevereFx.fan_release(_root, Vector3(0, 1.2, 0), dirs, 1.0)
	# Assert : un croissant de feu plein (ArrayMesh) en plus des flammes, aucun anneau
	assert_int(_meshes("ArrayMesh")).is_greater_equal(4)
	assert_int(_meshes("TorusMesh")).is_equal(0)


func test_bolt_carries_a_small_fire_blade_facing_its_course() -> void:
	var bolt := SevereFx.bolt_visual(Vector3.FORWARD)
	_root.add_child(bolt)
	var blade := bolt.get_node_or_null("LameEclat") as Node3D
	assert_object(blade).is_not_null()
	# La normale de la lame (axe Y local) suit la course : la lame se voit de face depuis l'arrière
	assert_float(absf(blade.global_basis.y.normalized().dot(Vector3.FORWARD))).is_greater(0.99)
