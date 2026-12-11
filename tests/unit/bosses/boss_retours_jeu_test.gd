extends GdUnitTestSuite
## Retours de Juan David en jeu (2026-12-10) : laser du Crapaud depuis le canon (portée réelle du faisceau), vague de
## pierre des ondes de choc (crête de la largeur et sous la hauteur de saut), pas de voile blanc figé à la mort.

const ShockwaveFx := preload("res://src/vfx/shockwave_fx.gd")
const LaserBeamFx := preload("res://src/vfx/laser_beam_fx.gd")
const RimFlash := preload("res://src/vfx/rim_flash.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_laser_pose_entre_bouche_et_impact() -> void:
	# Arrange
	var holder := auto_free(Node3D.new()) as Node3D
	add_child(holder)
	var beam := LaserBeamFx.make(holder, {"radius": 0.3})
	# Act
	LaserBeamFx.aim(beam, Vector3(0, 3, 0), Vector3(0, 0, -10), 0.0)
	# Assert : le ruban est tendu de la bouche à l'impact (posé en monde par le shader), éclats aux deux bouts
	var mat := (beam.get_node("Faisceau") as MeshInstance3D).material_override as ShaderMaterial
	assert_vector(mat.get_shader_parameter("p0")).is_equal(Vector3(0, 3, 0))
	assert_vector(mat.get_shader_parameter("p1")).is_equal(Vector3(0, 0, -10))
	assert_vector((beam.get_node("Bouche") as Node3D).global_position).is_equal_approx(Vector3(0, 3, 0), Vector3.ONE * 0.01)
	assert_array(LaserBeamFx.endpoints(beam)).is_equal([Vector3(0, 3, 0), Vector3(0, 0, -10)])


func test_laser_eteint_puis_visee_puis_tir() -> void:
	# Arrange
	var holder := auto_free(Node3D.new()) as Node3D
	add_child(holder)
	var beam := LaserBeamFx.make(holder, {})
	LaserBeamFx.aim(beam, Vector3(0, 3, 0), Vector3(0, 0, -10), 0.0)
	# Assert : éteint à la création
	assert_bool((beam.get_node("Faisceau") as Node3D).visible).is_false()
	assert_bool((beam.get_node("Aspiration") as CPUParticles3D).emitting).is_false()
	# Act / Assert : charge = trait de visée, gueule qui aspire l'énergie et s'allume
	LaserBeamFx.set_charge(beam, 0.5)
	assert_bool((beam.get_node("Visee") as Node3D).visible).is_true()
	assert_bool((beam.get_node("Faisceau") as Node3D).visible).is_false()
	assert_bool((beam.get_node("Aspiration") as CPUParticles3D).emitting).is_true()
	assert_float((beam.get_node("LueurBouche") as OmniLight3D).light_energy).is_greater(0.0)
	# Act / Assert : tir = gros faisceau, plus de trait de visée
	LaserBeamFx.fire(beam)
	LaserBeamFx.set_fire(beam, 1.0)
	assert_bool((beam.get_node("Faisceau") as Node3D).visible).is_true()
	assert_bool((beam.get_node("Visee") as Node3D).visible).is_false()
	assert_bool((beam.get_node("Aspiration") as CPUParticles3D).emitting).is_false()


func test_vague_de_pierre_suit_le_rayon() -> void:
	var holder := auto_free(Node3D.new()) as Node3D
	add_child(holder)
	var wave := ShockwaveFx.make(holder, Vector3(2, 0, 3), 12.0, 1.2, 0.54, Color(1, 0.5, 0.1))
	assert_bool(wave.visible).is_false()
	ShockwaveFx.advance(wave, 5.0, 0.4, 0.016)
	var mat := wave.material_override as ShaderMaterial
	assert_bool(wave.visible).is_true()
	assert_float(float(mat.get_shader_parameter("radius"))).is_equal(5.0)
	assert_float(float(mat.get_shader_parameter("half_width"))).is_equal(0.6)
	# Crête sous la hauteur de saut qui l'évite (BossRules.ring_hits : 0,6 m)
	assert_float(float(mat.get_shader_parameter("height"))).is_less(0.6)
	assert_float((wave.mesh as PlaneMesh).size.x).is_greater(24.0)


func test_le_coup_fatal_ne_laisse_pas_le_corps_allume() -> void:
	var host := auto_free(Node3D.new()) as Node3D
	add_child(host)
	var mat := StandardMaterial3D.new()
	var rim := RimFlash.new(host, [mat])
	rim.hit(Color.WHITE, Color.WHITE, 1.0, 1.0, 0.1, 0.2, "expo_out", 3.0)
	assert_float(mat.emission_energy_multiplier).is_greater(0.0)
	rim.clear()
	assert_float(mat.emission_energy_multiplier).is_equal(0.0)
