extends GdUnitTestSuite
## Attaques AAA de Brèche (2026-11-24, GDD feedback-et-juice § Attaques AAA > Brèche) : langage NOBLE demandé par Juan
## David (« un vrai protecteur », référence Galio) — pierre de taille en volume (dalles qui se soulèvent, merlons,
## piliers), aucun anneau ni fente plate au sol, plus aucune déchirure de Faille, plafond de pierres vivantes, rendu
## « peint » toujours disponible pour comparer. Présentation seulement : ces tests verrouillent les formes, les
## plafonds et les bascules, pas le rendu.

const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const GameData := preload("res://src/core/game_data.gd")

var _root: Node3D
var _saved_video := {}
var _saved_domain := {}


func before_test() -> void:
	_saved_video = (Settings.video as Dictionary).duplicate()
	_saved_domain = GameData.get_domain("hero_breche")
	_root = auto_free(Node3D.new())
	add_child(_root)


func after_test() -> void:
	Settings.video = _saved_video
	GameData._domains["hero_breche"] = _saved_domain


## Les données chargées sont en lecture seule : on pose une copie modifiée (leçon du 2026-11-23), remise en place
## après le test.
func _set_style(style: String) -> void:
	var d: Dictionary = GameData.get_domain("hero_breche").duplicate(true)
	(d["vfx"] as Dictionary)["style"] = style
	GameData._domains["hero_breche"] = d


func _meshes(type: String) -> int:
	var n := 0
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		var m := (c as MeshInstance3D).mesh
		if m != null and m.get_class() == type:
			n += 1
	return n


func _aaa() -> Dictionary:
	return GameData.get_domain("hero_breche")["vfx"]["aaa"]


func test_default_style_is_aaa() -> void:
	assert_str(str(GameData.get_domain("hero_breche")["vfx"].get("style", ""))).is_equal("aaa")
	assert_bool(BrecheFx.aaa()).is_true()


func test_wave_lifts_solid_stone_and_draws_no_ring_nor_flat_tear() -> void:
	# Act : onde de convergence du finisher
	BrecheFx.wave(_root, Vector3.ZERO, 2.8, 0.19, 0.3)
	await get_tree().create_timer(0.15).timeout
	# Assert : des pierres de taille (ArrayMesh) ; ni anneau, ni déchirure plate, ni anciens pics
	assert_int(_meshes("ArrayMesh")).is_greater_equal(6)
	assert_int(_meshes("TorusMesh")).is_equal(0)
	assert_int(_meshes("QuadMesh")).is_equal(0)
	assert_int(_meshes("CylinderMesh")).is_equal(0)


func test_citadel_wave_never_exceeds_its_tile_budget() -> void:
	# Arrange : la Citadelle couvre 8,3 m ; le côté des dalles s'élargit au lieu d'en ajouter
	var max_tiles := int(_aaa()["quake"]["max_tiles"])
	# Act
	BrecheFx.quake(_root, Vector3.ZERO, 8.3, 0.48, 1.0)
	# Assert : au plus max_tiles dalles + le merlon central (ses tambours)
	assert_int(_meshes("ArrayMesh")).is_less_equal(max_tiles + 4)
	assert_int(_meshes("ArrayMesh")).is_greater_equal(max_tiles / 2)


func test_living_stones_are_capped() -> void:
	# Act : dix séismes d'un coup (plus que le plafond)
	for i in 10:
		BrecheFx.quake(_root, Vector3(float(i), 0.0, 0.0), 3.0, 0.2, 0.5)
	# Assert
	assert_int(_meshes("ArrayMesh")).is_less_equal(int(_aaa()["max_stones"]))


func test_slab_tilts_up_then_settles_and_frees_itself() -> void:
	# Act : une dalle de 1 m qui bascule vers +X
	var s := BrecheFx.slab(_root, Vector3.ZERO, Vector3.RIGHT, 1.0, 30.0, 0.05)
	assert_object(s).is_not_null()
	await get_tree().create_timer(0.12).timeout
	# Assert : levée, elle bascule (son axe vertical penche) puis disparaît
	assert_float(s.global_basis.y.normalized().dot(Vector3.UP)).is_less(0.97)
	await get_tree().create_timer(0.6).timeout
	assert_bool(is_instance_valid(s)).is_false()


func test_pillar_is_stacked_drums_rising_to_its_height() -> void:
	# Act : pilier de 2,2 m (tambours de 0,55 m)
	var p := BrecheFx.pillar(_root, Vector3.ZERO, 2.2, 0.6, 0.5)
	await get_tree().create_timer(0.2).timeout
	# Assert : quatre tambours + base et chapiteau, sommet à hauteur voulue (pivot presque au sol)
	assert_int(p.get_child_count()).is_equal(6)
	assert_float(p.global_position.y).is_greater(-0.2)


func test_launched_rempart_carries_a_tube_trail_and_a_solid_front() -> void:
	# Arrange
	var wall := Node3D.new()
	_root.add_child(wall)
	# Act
	BrecheFx.rempart_launch(wall, Vector3.FORWARD, false, false)
	# Assert : traîne en tube et front de force en volume suivent le rempart
	assert_object(wall.get_node_or_null("TraineRempart")).is_not_null()
	var front := wall.get_node_or_null("FrontRempart") as MeshInstance3D
	assert_object(front).is_not_null()
	assert_bool(front.mesh is ArrayMesh).is_true()


func test_hit_never_puts_a_shape_in_front_of_the_target() -> void:
	# Act : touche simple d'un rempart parti vers −Z (la cible est à l'origine, le héros du côté +Z)
	BrecheFx.rempart_hit(_root, Vector3.ZERO, Vector3.FORWARD, false)
	# Assert : des dalles se soulèvent sous et derrière la cible, aucune entre elle et le héros
	var meshes := _root.find_children("*", "MeshInstance3D", true, false)
	assert_int(meshes.size()).is_greater(0)
	for c in meshes:
		assert_float((c as Node3D).global_position.z).is_less(0.5)


func test_guard_raises_a_crenel_of_merlons_that_turns_with_her() -> void:
	# Arrange
	var holder := Node3D.new()
	_root.add_child(holder)
	# Act
	var wall := BrecheFx.guard(holder, Vector3.FORWARD)
	var stones := wall.get_node_or_null("RempartPierre") as Node3D
	# Assert : un créneau de merlons, qui suit son regard
	assert_object(stones).is_not_null()
	assert_int(stones.get_child_count()).is_equal(int(_aaa()["guard"]["merlons"]))
	BrecheFx.face_guard(wall, Vector3.RIGHT)
	assert_float((-stones.global_basis.z).dot(Vector3.RIGHT)).is_greater(0.99)


func test_peint_style_keeps_the_old_spikes_for_comparison() -> void:
	# Arrange
	_set_style("peint")
	# Act
	BrecheFx.wave(_root, Vector3.ZERO, 2.8, 0.19, 0.3)
	# Assert : les anciens pics (cylindres) reviennent, aucune pierre de taille
	assert_bool(BrecheFx.aaa()).is_false()
	assert_int(_meshes("CylinderMesh")).is_greater(0)
	assert_int(_meshes("ArrayMesh")).is_equal(0)


func test_citadel_towers_never_steal_the_wave_slabs() -> void:
	# Arrange : la préparation de l'ultime lève les tours et des pierres qui flottent (relecture du 2026-11-24)
	BrecheFx.citadel_rise(_root, Vector3.ZERO, 0.48)
	var before := _meshes("ArrayMesh")
	# Act : la vague part pendant que les tours tiennent
	BrecheFx.quake(_root, Vector3.ZERO, 8.3, 0.48, 1.0)
	# Assert : la vague a gardé l'essentiel de ses dalles
	var max_tiles := int(_aaa()["quake"]["max_tiles"])
	assert_int(_meshes("ArrayMesh") - before).is_greater_equal(int(max_tiles * 0.8))


func test_waiting_slab_stays_hidden_until_the_wave_reaches_it() -> void:
	# Act : dalle qui ne part que dans 0,3 s
	var s := BrecheFx.slab(_root, Vector3.ZERO, Vector3.RIGHT, 1.0, 30.0, 0.1, 0.3)
	# Assert : cachée d'abord (la grille n'apparaît pas d'un coup), visible une fois partie
	assert_bool(s.visible).is_false()
	await get_tree().create_timer(0.35).timeout
	assert_bool(s.visible).is_true()


func test_citadel_towers_frame_her_and_never_stand_toward_the_camera() -> void:
	# Act : elle regarde vers −Z (la caméra est derrière elle, vers +Z)
	BrecheFx.citadel_rise(_root, Vector3.ZERO, 0.48, Vector3.FORWARD)
	# Assert : chaque tour est sur un côté, jamais derrière elle ni droit devant (la cible reste visible)
	var towers := 0
	for c in _root.get_children():
		if c is Node3D and c.get_child_count() >= 3:
			towers += 1
			var d := Vector3((c as Node3D).global_position.x, 0.0, (c as Node3D).global_position.z).normalized()
			assert_float(d.dot(Vector3.FORWARD)).is_greater(-0.1)
			assert_float(absf(d.x)).is_greater(0.8)
	assert_int(towers).is_greater_equal(2)


func test_no_slab_rises_between_the_camera_and_her() -> void:
	# Arrange : caméra derrière elle (vers +Z), qui la regarde
	var cam := Camera3D.new()
	_root.add_child(cam)
	cam.global_position = Vector3(0.0, 6.0, 8.0)
	cam.look_at(Vector3.ZERO)
	cam.make_current()
	# Act
	BrecheFx.quake(_root, Vector3.ZERO, 6.0, 0.0, 1.0)
	# Assert : rien dans le couloir caméra → héros (côté +Z, à moins de 1,2 m de l'axe) ni sous ses pieds ; il reste
	# des dalles ailleurs (sur les côtés et devant)
	var in_corridor := 0
	var others := 0
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		var p := (c as Node3D).global_position
		if p.z > 0.3 and absf(p.x) < 1.0:
			in_corridor += 1
		else:
			others += 1
	assert_int(in_corridor).is_equal(0)
	assert_int(others).is_greater(10)
