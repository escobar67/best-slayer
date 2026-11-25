extends GdUnitTestSuite
## Attaques AAA de Brèche (2026-11-25, GDD feedback-et-juice § Brèche) : la pierre qui se soulève EN VOLUME, fissures
## rayonnantes et jamais d'anneau au sol, déchirures en fuseau plein, mur de garde en dalles, traînes de vide en tube,
## plafond de blocs, rendu « peint » toujours disponible pour comparer. Présentation seulement : ces tests verrouillent
## les formes et les bascules, pas le rendu.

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


## Les données chargées sont en lecture seule : on pose une copie modifiée (leçon du 2026-11-23).
func _set_vfx(key: String, value: Variant) -> void:
	var d: Dictionary = GameData.get_domain("hero_breche").duplicate(true)
	(d["vfx"] as Dictionary)[key] = value
	GameData._domains["hero_breche"] = d


func _meshes(type: String) -> Array[MeshInstance3D]:
	var out: Array[MeshInstance3D] = []
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		var m := (c as MeshInstance3D).mesh
		if m != null and m.get_class() == type:
			out.append(c as MeshInstance3D)
	return out


func _stones() -> int:
	var n := 0
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		var mat := (c as MeshInstance3D).material_override as ShaderMaterial
		if mat != null and mat.shader == BrecheFx.STONE_SHADER:
			n += 1
	return n


func test_default_style_is_aaa() -> void:
	assert_str(str(GameData.get_domain("hero_breche")["vfx"].get("style", ""))).is_equal("aaa")
	assert_bool(BrecheFx.aaa()).is_true()


func test_eruption_raises_faceted_stones_and_no_flat_panel_or_ring() -> void:
	# Act : onde de la convergence des remparts
	BrecheFx.wave(_root, Vector3.ZERO, 3.0, 0.2, 0.68)
	# Assert : des blocs de pierre en volume ; plus de pics en cône, de panneau de déchirure ni d'anneau
	assert_int(_stones()).is_greater_equal(10)
	assert_int(_meshes("CylinderMesh").size()).is_equal(0)
	assert_int(_meshes("QuadMesh").size()).is_equal(0)
	assert_int(_meshes("TorusMesh").size()).is_equal(0)


func test_eruption_cracks_run_outward_in_several_directions_not_a_ring() -> void:
	# Act
	BrecheFx.erupt(_root, Vector3.ZERO, 4.0, 0.0, 0.5)
	# Assert : les éclats couvrent plusieurs directions (fissures rayonnantes) et à des distances variées du centre
	# (un anneau les mettrait tous à la même distance)
	var sectors := {}
	var dists: Array[float] = []
	for mi in _meshes("ArrayMesh"):
		if (mi.material_override as ShaderMaterial) == null or (mi.material_override as ShaderMaterial).shader != BrecheFx.STONE_SHADER:
			continue
		var p := Vector2(mi.global_position.x, mi.global_position.z)
		if p.length() < 0.3:
			continue
		sectors[int(floor((p.angle() + PI) / (TAU / 8.0)))] = true
		dists.append(p.length())
	assert_int(sectors.size()).is_greater_equal(4)
	dists.sort()
	assert_float(dists[dists.size() - 1] - dists[0]).is_greater(1.5)


func test_stones_are_capped_to_keep_the_draw_budget() -> void:
	# Act : trois Citadelles d'un coup
	for i in 3:
		BrecheFx.erupt(_root, Vector3(i * 2.0, 0.0, 0.0), 8.3, 0.48, 1.0)
	# Assert
	var cap := int((GameData.get_domain("hero_breche")["vfx"]["aaa"] as Dictionary).get("max_stones", 90))
	assert_int(_stones()).is_less_equal(cap)


func test_stones_sink_back_and_free_themselves() -> void:
	# Act
	var s := BrecheFx.shard(_root, Vector3.ZERO, Vector3.FORWARD, 1.0, 0.05)
	# Assert : l'éclat a l'échelle voulue (hauteur 1 m), puis disparaît
	assert_object(s).is_not_null()
	assert_float(s.global_basis.y.length()).is_equal_approx(1.0, 0.01)
	await get_tree().create_timer(0.7).timeout
	assert_bool(is_instance_valid(s)).is_false()


func test_rift_is_a_solid_spindle_not_a_camera_panel() -> void:
	# Act
	var r := BrecheFx.rift_aaa(_root, Vector3.ZERO, 2.0, 0.9, 0.2)
	# Assert
	assert_object(r).is_not_null()
	assert_str(r.mesh.get_class()).is_equal("ArrayMesh")
	var box := r.mesh.get_aabb()
	assert_float(box.size.z).is_greater(0.2)
	assert_float(box.size.x).is_greater(0.5)


func test_guard_raises_a_stone_wall_in_front_and_sinks_it() -> void:
	var holder: Node3D = auto_free(Node3D.new())
	_root.add_child(holder)
	# Act
	var wall := BrecheFx.guard(holder, Vector3.FORWARD)
	await get_tree().create_timer(0.3).timeout
	# Assert : un mur de dalles devant elle (−Z), plus de cylindre de lumière
	var g: Dictionary = (GameData.get_domain("hero_breche")["vfx"]["aaa"] as Dictionary)["guard"]
	assert_int(wall.get_child_count()).is_equal(int(g["slabs"]))
	var front := Vector3.ZERO
	for c in wall.get_children():
		front += (c as Node3D).global_position
	assert_float(front.z / float(wall.get_child_count())).is_less(-0.5)
	assert_object(wall.mesh).is_null()
	# Elle tourne : le mur suit
	BrecheFx.face_guard(wall, Vector3.RIGHT)
	assert_float((-wall.global_basis.z).dot(Vector3.RIGHT)).is_greater(0.99)
	BrecheFx.close_guard(wall)
	await get_tree().create_timer(0.4).timeout
	assert_bool(is_instance_valid(wall)).is_false()


func test_launched_rampart_carries_a_tube_trail_and_an_energy_front() -> void:
	var wall: Node3D = auto_free(Node3D.new())
	_root.add_child(wall)
	# Act
	BrecheFx.rempart_launch(_root, wall, Vector3.ZERO, Vector3(0, 0, -5), 0.16, false)
	# Assert : une traîne en tube accrochée au rempart, un croissant d'énergie en volume dans la scène
	var trails := 0
	for c in wall.get_children():
		if c.get_script() == BrecheFx.FxTrail:
			trails += 1
	assert_int(trails).is_equal(1)
	assert_int(_meshes("ArrayMesh").size()).is_greater_equal(1)


func test_painted_style_restores_the_old_spikes() -> void:
	_set_vfx("style", "peint")
	# Act
	BrecheFx.wave(_root, Vector3.ZERO, 3.0, 0.2, 0.68)
	# Assert
	assert_int(_meshes("CylinderMesh").size()).is_greater(0)
	assert_int(_stones()).is_equal(0)
