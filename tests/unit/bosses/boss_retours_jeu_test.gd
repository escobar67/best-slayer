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



func test_laser_en_volume_sans_ruban_plat_ni_eclat_qui_cache_la_tete() -> void:
	# 4e retour de Juan David (2026-12-11) : « trop lumineux, on ne voit plus la tête », « un carré lumineux autour
	# du rayon ». Le faisceau est fait de tubes (bords effacés par l'angle de vue), tous tendus de la bouche à l'impact.
	# Arrange
	var cfg: Dictionary = GameData.load_json("res://assets/data/bosses.json")["mere_crachat"]["attacks"]["jet"]["beam"]
	var holder := auto_free(Node3D.new()) as Node3D
	add_child(holder)
	var beam := LaserBeamFx.make(holder, cfg)
	# Act
	LaserBeamFx.aim(beam, Vector3(0, 3, 0), Vector3(0, 0, -30), 0.0)
	# Assert : chaque couche est un tube posé entre la bouche et l'impact, le cœur est la couche la plus fine
	var radii: Array[float] = []
	for layer: Dictionary in cfg["layers"]:
		var mat := (beam.get_node(str(layer["id"])) as MeshInstance3D).material_override as ShaderMaterial
		assert_str(mat.shader.resource_path).is_equal("res://assets/shaders/laser_tube.gdshader")
		assert_vector(mat.get_shader_parameter("p0")).is_equal(Vector3(0, 3, 0))
		assert_vector(mat.get_shader_parameter("p1")).is_equal(Vector3(0, 0, -30))
		radii.append(float(mat.get_shader_parameter("radius")))
	assert_float(radii[0]).is_equal(radii.min())
	# L'éclat de la bouche reste plus petit que la tête du Crapaud (environ 2 m) : il ne la cache plus
	assert_float(float(cfg["muzzle_flare"])).is_less(2.0)


func test_laser_tir_anime_chaleur_flux_et_sol() -> void:
	# 5e retour de Juan David (2026-12-11) : chaleur, particules qui filent le long du rayon, sol éclairé tout du long.
	# Arrange
	var cfg: Dictionary = GameData.load_json("res://assets/data/bosses.json")["mere_crachat"]["attacks"]["jet"]["beam"]
	var holder := auto_free(Node3D.new()) as Node3D
	add_child(holder)
	var beam := LaserBeamFx.make(holder, cfg)
	LaserBeamFx.aim(beam, Vector3(0, 3, 0), Vector3(0, 1.4, -40), 0.0)
	# Act
	LaserBeamFx.fire(beam)
	LaserBeamFx.set_fire(beam, 1.0)
	# Assert : brume tendue sur le faisceau, flux tourné vers l'impact et assez rapide pour le traverser
	var heat := (beam.get_node("Chaleur") as MeshInstance3D).material_override as ShaderMaterial
	assert_vector(heat.get_shader_parameter("p1")).is_equal(Vector3(0, 1.4, -40))
	var flux := beam.get_node("Flux") as CPUParticles3D
	assert_bool(flux.emitting).is_true()
	assert_vector(-flux.global_basis.z).is_equal_approx(Vector3(0, -1.6, -40).normalized(), Vector3.ONE * 0.01)
	assert_float(flux.initial_velocity_min * flux.lifetime).is_greater_equal(39.0)
	# Sol : lueur couchée sous le faisceau, à hauteur du sol, et lumières allumées
	var pool := beam.get_node("SolLueur") as MeshInstance3D
	assert_bool(pool.visible).is_true()
	assert_float(pool.global_position.y).is_less(0.2)
	assert_float((beam.get_node("Sol0") as OmniLight3D).light_energy).is_greater(0.0)


func test_laser_seme_poussieres_et_etincelles_tout_le_long() -> void:
	# 7e retour de Juan David (2026-12-11) : petites particules qui se détachent du rayon, comme la référence ArtStation.
	# Arrange
	var cfg: Dictionary = GameData.load_json("res://assets/data/bosses.json")["mere_crachat"]["attacks"]["jet"]["beam"]
	var holder := auto_free(Node3D.new()) as Node3D
	add_child(holder)
	var beam := LaserBeamFx.make(holder, cfg)
	# Act
	LaserBeamFx.aim(beam, Vector3(0, 3, 0), Vector3(0, 1.4, -40), 0.0)
	LaserBeamFx.fire(beam)
	LaserBeamFx.set_fire(beam, 1.0)
	# Assert : émises sur toute la longueur du faisceau, en coordonnées monde, filant vers le mur
	for shed_name: String in ["Poussieres", "Etincelles"]:
		var shed := beam.get_node(shed_name) as CPUParticles3D
		assert_bool(shed.emitting).is_true()
		assert_bool(shed.local_coords).is_false()
		assert_float(shed.emission_box_extents.z).is_greater_equal(19.9)
		assert_vector(shed.global_position).is_equal_approx(Vector3(0, 2.2, -20), Vector3.ONE * 0.01)
		assert_vector(-shed.global_basis.z).is_equal_approx(Vector3(0, -1.6, -40).normalized(), Vector3.ONE * 0.01)
	LaserBeamFx.set_fire(beam, 0.0)
	assert_bool((beam.get_node("Poussieres") as CPUParticles3D).emitting).is_false()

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
	# Ruban déplacé par le shader (audit des ondes 2026-12-13) : boîte englobante à la taille finale de la vague
	assert_float(wave.custom_aabb.size.x).is_greater(24.0)


func test_le_coup_fatal_ne_laisse_pas_le_corps_allume() -> void:
	var host := auto_free(Node3D.new()) as Node3D
	add_child(host)
	var mat := StandardMaterial3D.new()
	var rim := RimFlash.new(host, [mat])
	rim.hit(Color.WHITE, Color.WHITE, 1.0, 1.0, 0.1, 0.2, "expo_out", 3.0)
	assert_float(mat.emission_energy_multiplier).is_greater(0.0)
	rim.clear()
	assert_float(mat.emission_energy_multiplier).is_equal(0.0)
