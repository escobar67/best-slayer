extends GdUnitTestSuite
## Attaques AAA de Brèche (2026-11-24, GDD feedback-et-juice § Attaques AAA > Brèche) : langage NOBLE demandé par Juan
## David — ses remparts volants libèrent des VAGUES D'ÉNERGIE en volume, dressées à mi-hauteur ; aucun anneau ni fente
## plate au sol, plus aucune déchirure de Faille, jamais rien entre la caméra et le héros, plafond de vagues vivantes,
## rendu « peint » toujours disponible pour comparer. Présentation seulement : ces tests verrouillent les formes, les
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


## Pivots des vagues d'énergie : un nœud dont l'unique enfant est un front plein (ArrayMesh).
func _wave_pivots() -> Array[Node3D]:
	var out: Array[Node3D] = []
	for c in _root.get_children():
		if c is Node3D and c.get_child_count() == 1 and c.get_child(0) is MeshInstance3D \
				and (c.get_child(0) as MeshInstance3D).mesh is ArrayMesh:
			out.append(c as Node3D)
	return out


func _aaa() -> Dictionary:
	return GameData.get_domain("hero_breche")["vfx"]["aaa"]


func test_default_style_is_aaa() -> void:
	assert_str(str(GameData.get_domain("hero_breche")["vfx"].get("style", ""))).is_equal("aaa")
	assert_bool(BrecheFx.aaa()).is_true()


func test_wave_is_a_standing_solid_front_with_no_ground_ring_nor_flat_tear() -> void:
	# Act : onde de convergence du finisher
	BrecheFx.wave(_root, Vector3.ZERO, 2.8, 0.19, 0.3)
	# Assert : des fronts pleins (ArrayMesh), dressés au-dessus du sol ; ni anneau, ni déchirure plate, ni anciens pics
	assert_int(_meshes("ArrayMesh")).is_greater_equal(1)
	assert_int(_meshes("TorusMesh")).is_equal(0)
	assert_int(_meshes("QuadMesh")).is_equal(0)
	assert_int(_meshes("CylinderMesh")).is_equal(0)
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		if (c as MeshInstance3D).mesh is ArrayMesh:
			assert_float((c as Node3D).global_position.y).is_greater(0.3)


func test_energy_wave_grows_to_its_radius_then_frees_itself() -> void:
	# Act : vague de 0,4 à 3 m en 0,2 s
	var w := BrecheFx.energy_wave(_root, Vector3.ZERO, Vector3.FORWARD, 0.4, 3.0, 60.0, 0.2)
	assert_object(w).is_not_null()
	assert_float(w.scale.x).is_equal_approx(0.4, 0.01)
	await get_tree().create_timer(0.15).timeout
	# Assert : elle s'est élargie (le rayon grandit, la hauteur du front reste), puis disparaît
	assert_float(w.scale.x).is_greater(2.0)
	assert_float(w.scale.y).is_equal_approx(1.0, 0.001)
	await get_tree().create_timer(0.2).timeout
	assert_bool(is_instance_valid(w)).is_false()


func test_living_waves_are_capped() -> void:
	# Act : vingt vagues d'un coup (plus que le plafond)
	for i in 20:
		BrecheFx.energy_wave(_root, Vector3(float(i), 0.0, 0.0), Vector3.FORWARD, 0.4, 3.0, 60.0, 1.0)
	# Assert
	assert_int(_meshes("ArrayMesh")).is_less_equal(int(_aaa()["wave"]["max_waves"]))


func test_wave_runs_away_from_the_camera() -> void:
	# Arrange : caméra derrière elle (vers +Z), qui la regarde
	var cam := Camera3D.new()
	_root.add_child(cam)
	cam.global_position = Vector3(0.0, 6.0, 8.0)
	cam.look_at(Vector3.ZERO)
	cam.make_current()
	# Act : grande vague centrée sur elle (ultime)
	BrecheFx.wave(_root, Vector3.ZERO, 8.3, 0.48, 1.0)
	# Assert : chaque front part vers le fond de l'écran (−Z), jamais vers la caméra
	var fronts := _wave_pivots()
	for w in fronts:
		assert_float((-w.global_basis.z).normalized().dot(Vector3.FORWARD)).is_greater(0.9)
	assert_int(fronts.size()).is_greater_equal(1)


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


func test_combo_hit_sends_a_small_wave_forward_never_in_front_of_the_target() -> void:
	# Act : touche simple d'un rempart parti vers −Z (la cible est à l'origine, le héros du côté +Z)
	BrecheFx.rempart_hit(_root, Vector3.ZERO, Vector3.FORWARD, false)
	# Assert : une petite vague part de la cible vers l'avant (−Z), rien vers le héros
	var waves := _wave_pivots()
	for w in waves:
		assert_float((-w.global_basis.z).normalized().dot(Vector3.FORWARD)).is_greater(0.99)
	assert_int(waves.size()).is_equal(1)


func test_guard_raises_an_energy_shield_that_turns_with_him() -> void:
	# Arrange
	var holder := Node3D.new()
	_root.add_child(holder)
	# Act
	var wall := BrecheFx.guard(holder, Vector3.FORWARD)
	var shield := wall.get_node_or_null("Bouclier") as Node3D
	# Assert : deux arcs pleins (l'ogive), qui suivent son regard
	assert_object(shield).is_not_null()
	assert_int(shield.get_child_count()).is_equal(2)
	BrecheFx.face_guard(wall, Vector3.RIGHT)
	assert_float((-shield.global_basis.z).dot(Vector3.RIGHT)).is_greater(0.99)


func test_citadel_windup_spins_two_energy_arcs_around_him() -> void:
	# Act
	BrecheFx.citadel_windup(_root, Vector3.ZERO, 0.48, Vector3.FORWARD)
	# Assert : un pivot portant deux arcs pleins, à hauteur de buste
	var found := false
	for c in _root.get_children():
		if c is Node3D and c.get_child_count() == 2 and c.get_child(0) is MeshInstance3D and c.get_child(1) is MeshInstance3D:
			found = true
			assert_float((c as Node3D).global_position.y).is_greater(0.5)
	assert_bool(found).is_true()


func test_peint_style_keeps_the_old_spikes_for_comparison() -> void:
	# Arrange
	_set_style("peint")
	# Act
	BrecheFx.wave(_root, Vector3.ZERO, 2.8, 0.19, 0.3)
	# Assert : les anciens pics (cylindres) reviennent, aucun front d'énergie
	assert_bool(BrecheFx.aaa()).is_false()
	assert_int(_meshes("CylinderMesh")).is_greater(0)
	assert_int(_meshes("ArrayMesh")).is_equal(0)


func test_convergence_wave_opens_away_from_him_and_wraps_the_target_group() -> void:
	# Act : convergence à 3 m devant lui (héros à l'origine, impact vers −Z)
	BrecheFx.wave(_root, Vector3(0.0, 0.0, -3.0), 2.8, 0.19, 0.3, Vector3.ZERO)
	# Assert : le front part à l'opposé de lui (−Z) et s'ouvre sur presque tout le tour (la moitié proche passe devant
	# les ennemis, sinon ils cachent la vague)
	var fronts := _wave_pivots()
	assert_int(fronts.size()).is_greater_equal(1)
	assert_float((-fronts[0].global_basis.z).normalized().dot(Vector3.FORWARD)).is_greater(0.99)
	var aabb := (fronts[0].get_child(0) as MeshInstance3D).mesh.get_aabb()
	assert_float(aabb.end.z).is_greater(0.5)
