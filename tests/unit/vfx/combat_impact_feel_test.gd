extends GdUnitTestSuite
## Lame qui monte en puissance, traces de combat et énergie aspirée (2026-12-30, idées 2, 4 et 5 des réels).

const BladeHeat := preload("res://src/vfx/blade_heat.gd")
const GroundScars := preload("res://src/vfx/ground_scars.gd")
const EnergyDraw := preload("res://src/vfx/energy_draw.gd")

const HEAT_CFG := {"levels": [0.2, 0.5, 1.0], "emission_add": 4.0, "aura_add": 2.0, "aura_width_add": 1.0, "strike_flash": 0.0,
	"release_flash": 0.5, "hold_s": 0.7, "cool_half_s": 0.1, "release_hold_s": 0.05, "release_half_s": 0.1, "release_embers": 0}

var _world: Node3D


func before_test() -> void:
	_world = auto_free(Node3D.new())
	add_child(_world)
	var body := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	shape.shape = WorldBoundaryShape3D.new()
	body.add_child(shape)
	_world.add_child(body)
	await get_tree().physics_frame


func _blade() -> Array:
	var blade := MeshInstance3D.new()
	blade.mesh = BoxMesh.new()
	_world.add_child(blade)
	var mat := StandardMaterial3D.new()
	mat.emission_enabled = true
	var heat := BladeHeat.new()
	_world.add_child(heat)
	heat.setup(blade, mat, null, 1.0, HEAT_CFG)
	return [heat, mat]


func test_each_hit_of_the_combo_heats_the_blade_more() -> void:
	var made := _blade()
	var heat: Node = made[0]
	var mat: StandardMaterial3D = made[1]
	var seen: Array[float] = []
	for step in 3:
		heat.call("strike", step, step == 2)
		heat.call("_process", 0.0)
		seen.append(mat.emission_energy_multiplier)
	assert_float(seen[0]).is_greater(1.0)
	assert_float(seen[1]).is_greater(seen[0])
	assert_float(seen[2]).is_greater(seen[1])


func test_blade_calms_down_after_the_release() -> void:
	var made := _blade()
	made[0].call("strike", 2, true)
	for i in 120:
		made[0].call("_process", 1.0 / 60.0)
	assert_float(made[0].get("heat")).is_equal(0.0)
	assert_float((made[1] as StandardMaterial3D).emission_energy_multiplier).is_equal_approx(1.0, 0.001)
	assert_bool(made[0].is_processing()).is_false()


## Ultime lancé lame froide : la charge monte puis la lame redevient froide (elle restait bloquée à pleine chaleur).
func test_charge_from_a_cold_blade_rises_then_cools() -> void:
	var made := _blade()
	var heat: Node = made[0]
	var mat: StandardMaterial3D = made[1]
	heat.call("charge", 1.0, 0.2)
	heat.call("_process", 1.0 / 60.0)
	assert_bool(heat.is_processing()).is_true()
	await get_tree().create_timer(0.24).timeout
	assert_float(mat.emission_energy_multiplier).is_greater(3.0)
	for i in 120:
		heat.call("_process", 1.0 / 60.0)
	assert_float(heat.get("heat")).is_equal(0.0)
	assert_float(mat.emission_energy_multiplier).is_equal_approx(1.0, 0.001)


## La lame ne blanchit qu'au dernier coup : turquoise franc avant.
func test_blade_turns_white_only_at_full_heat() -> void:
	var made := _blade()
	var cfg := HEAT_CFG.duplicate()
	cfg["cool_tint"] = "#40F0E0"
	(made[1] as StandardMaterial3D).emission = Color.WHITE
	made[0].call("setup", made[0].get("_blade"), made[1], null, 1.0, cfg)
	made[0].call("strike", 1, false)
	made[0].call("_process", 0.0)
	assert_float((made[1] as StandardMaterial3D).emission.r).is_less(0.4)
	made[0].call("strike", 2, true)
	made[0].call("_process", 0.0)
	assert_float((made[1] as StandardMaterial3D).emission.r).is_greater(0.95)


func test_heat_and_energy_never_add_a_lamp() -> void:
	var made := _blade()
	made[0].call("strike", 2, true)
	var target := Node3D.new()
	_world.add_child(target)
	assert_object(EnergyDraw.spawn(_world, target, Vector3.UP, Color.CYAN, 0.3)).is_not_null()
	assert_array(_world.find_children("*", "Light3D", true, false)).is_empty()


func test_scars_stay_dark_and_capped() -> void:
	var c := GroundScars.cfg()
	for i in int(c["max"]) + 5:
		assert_object(GroundScars.cut(_world, Vector3(i, 0, 0), Vector3.FORWARD, "fantassin_finisher")).is_not_null()
	assert_int(GroundScars.alive(_world)).is_equal(int(c["max"]))
	assert_int(GroundScars.cap(c, 0)).is_less(int(c["max"]))
	assert_float(float(c["hold_s"])).is_greater(1.0)
	var code := (load("res://assets/shaders/fx_ground_scar.gdshader") as Shader).code
	assert_bool("EMISSION" in code or "blend_add" in code or "unshaded" in code).is_false()


## La trace part à côté de l'axe du coup, un côté puis l'autre : dans l'axe, le héros la cacherait à la caméra.
func test_scars_open_beside_the_hero_on_alternate_sides() -> void:
	var a := GroundScars.cut(_world, Vector3.ZERO, Vector3.FORWARD, "fantassin_finisher")
	var b := GroundScars.cut(_world, Vector3.ZERO, Vector3.FORWARD, "fantassin_finisher")
	assert_float(absf(a.global_position.x)).is_greater(0.5)
	assert_float(a.global_position.x * b.global_position.x).is_less(0.0)


## Une trace s'arrête au bord d'un îlot au lieu de flotter dans le vide.
func test_a_scar_never_overhangs_a_ledge() -> void:
	var ledge := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(6.0, 0.8, 2.4)
	shape.shape = box
	ledge.add_child(shape)
	_world.add_child(ledge)
	ledge.position = Vector3(30.0, 0.4, 0.0)
	await get_tree().physics_frame
	await get_tree().physics_frame
	var scar := GroundScars.cut(_world, Vector3(30.0, 0.8, 0.9), Vector3.FORWARD, "breche_finisher", 3.2)
	assert_object(scar).is_not_null()
	for end: float in [-0.5, 0.5]:
		var at := scar.global_transform * Vector3(0.0, 0.0, end)
		assert_float(absf(at.z)).is_less_equal(1.21)
		assert_float(at.y).is_between(0.8, 0.85)


func test_no_scar_in_the_air_or_without_direction() -> void:
	assert_object(GroundScars.cut(_world, Vector3(0, 6, 0), Vector3.FORWARD, "fantassin_finisher")).is_null()
	assert_object(GroundScars.cut(_world, Vector3.ZERO, Vector3.UP, "fantassin_finisher")).is_null()
	assert_object(GroundScars.cut(_world, Vector3.ZERO, Vector3.FORWARD, "inconnu")).is_null()


## Tous les filets finissent dans l'arme, et leur rayon ne fait que se refermer.
func test_energy_ends_inside_the_weapon() -> void:
	var to := Vector3(0.6, 1.4, 0.2)
	var filament := PackedFloat32Array([1.2, 0.5, 2.6, 0.0, 0.1])
	assert_vector(EnergyDraw.path(Vector3.ZERO, to, filament, 1.7, 1.0)).is_equal_approx(to, Vector3.ONE * 0.001)
	var last := INF
	for i in 11:
		var d := EnergyDraw.path(Vector3.ZERO, to, filament, 1.7, i / 10.0).distance_to(to)
		assert_float(d).is_less_equal(last + 0.02)
		last = d


## Un filet est une bande continue : un seul maillage, chaque morceau partage ses sommets avec le suivant.
func test_energy_ribbons_have_no_seams() -> void:
	var target := Node3D.new()
	_world.add_child(target)
	var draw := EnergyDraw.spawn(_world, target, Vector3.UP, Color.CYAN, 2.0) as MeshInstance3D
	draw.call("_process", 0.8)
	var arrays := draw.mesh.surface_get_arrays(0)
	assert_int(draw.mesh.get_surface_count()).is_equal(1)
	var strips := (draw.get("_seeds") as Array).size()
	assert_int((arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()).is_equal(strips * (EnergyDraw.SEGMENTS + 1) * 2)
	assert_int((arrays[Mesh.ARRAY_INDEX] as PackedInt32Array).size()).is_equal(strips * EnergyDraw.SEGMENTS * 6)


func test_energy_leaves_nothing_behind() -> void:
	var target := Node3D.new()
	_world.add_child(target)
	var draw := EnergyDraw.spawn(_world, target, Vector3.UP, Color.CYAN, 0.2)
	await get_tree().create_timer(0.5).timeout
	assert_bool(is_instance_valid(draw)).is_false()
