extends GdUnitTestSuite
## Retours de Juan David en jeu (2026-12-10) : laser du Crapaud depuis le canon (portée réelle du faisceau), vague de
## pierre des ondes de choc (crête de la largeur et sous la hauteur de saut), pas de voile blanc figé à la mort.

const MereCrachat := preload("res://src/gameplay/bosses/mere_crachat.gd")
const ShockwaveFx := preload("res://src/vfx/shockwave_fx.gd")
const LaserBeamFx := preload("res://src/vfx/laser_beam_fx.gd")
const RimFlash := preload("res://src/vfx/rim_flash.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_beam_reach_suit_la_geometrie_du_faisceau() -> void:
	# Bouche 2,4 m devant à 3 m de haut, sol à 16 m : le faisceau passe sous 1,9 m à 16 − 13,6 × 1,9 / 3 = 7,387 m
	var cfg := {"length": 16.0, "beam": {"muzzle_forward": 2.4, "muzzle_height": 3.0, "hit_height": 1.9}}
	assert_float(MereCrachat.beam_reach(cfg)).is_equal_approx(7.3867, 0.001)
	# Hauteur de coup au moins égale à la bouche : tout le faisceau touche dès la bouche
	cfg["beam"]["hit_height"] = 5.0
	assert_float(MereCrachat.beam_reach(cfg)).is_equal_approx(2.4, 0.001)


func test_le_jet_des_donnees_touche_avant_le_bout_de_l_arc() -> void:
	var jet: Dictionary = ((GameData.get_domain("bosses")["mere_crachat"] as Dictionary)["attacks"] as Dictionary)["jet"]
	var reach := MereCrachat.beam_reach(jet)
	assert_float(reach).is_greater(float(jet["start"]))
	assert_float(reach).is_less(float(jet["length"]) * 0.6)


func test_laser_pose_entre_bouche_et_impact() -> void:
	var holder := auto_free(Node3D.new()) as Node3D
	add_child(holder)
	var beam := LaserBeamFx.make(holder, {"radius": 0.3})
	LaserBeamFx.aim(beam, Vector3(0, 3, 0), Vector3(0, 0, -10), 0.0)
	var core := beam.get_node("Coeur") as Node3D
	assert_vector(core.global_position).is_equal_approx(Vector3(0, 1.5, -5), Vector3.ONE * 0.01)
	assert_float(core.global_basis.y.length()).is_equal_approx(Vector3(0, 3, 10).length(), 0.01)
	assert_vector((beam.get_node("Impact") as Node3D).global_position).is_equal_approx(Vector3(0, 0, -10), Vector3.ONE * 0.01)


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
