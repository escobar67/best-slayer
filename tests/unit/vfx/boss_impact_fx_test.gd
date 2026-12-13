extends GdUnitTestSuite
## Impacts au sol et ondes de choc des boss (audit extérieur du 2026-12-13, production/audits/2026-12-13-ondes-boss.md) :
## l'impact tient dans sa zone, la vague reste pleine tant qu'elle frappe, chaque boss a sa signature et son son,
## la secousse s'atténue avec la distance, les effets sont rejouables chez l'invité.

const BossImpactFx := preload("res://src/vfx/boss_impact_fx.gd")
const ShockwaveFx := preload("res://src/vfx/shockwave_fx.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const GameData := preload("res://src/core/game_data.gd")
const BOSSES := ["contremaitre", "grand_recycleur", "astrarique", "mere_crachat"]
const BOSS_FILES := ["res://src/gameplay/bosses/contremaitre.gd", "res://src/gameplay/bosses/grand_recycleur.gd",
	"res://src/gameplay/bosses/astrarique.gd", "res://src/gameplay/bosses/mere_crachat.gd"]


func _world() -> Node3D:
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	return world


func test_felt_trauma_fades_with_distance_down_to_the_floor_share() -> void:
	# Arrange / Act
	var contact := BossImpactFx.felt_trauma(0.6, 30.0, 0.0, 0.15)
	var half := BossImpactFx.felt_trauma(0.6, 30.0, 15.0, 0.0)
	var far := BossImpactFx.felt_trauma(0.6, 30.0, 50.0, 0.15)
	# Assert
	assert_float(contact).is_equal_approx(0.6, 0.0001)
	assert_float(half).is_equal_approx(0.15, 0.0001)
	assert_float(far).is_equal_approx(0.09, 0.0001)


func test_every_boss_has_its_own_signature_and_its_own_impact_sound() -> void:
	# Arrange
	var audio: Dictionary = GameData.get_domain("audio").get("events", {})
	var sounds := {}
	for boss_id: String in BOSSES:
		# Act
		var look := ShockwaveFx.signature(BossImpactFx.signature_name(boss_id))
		var sound := str(look.get("sound", ""))
		# Assert : un son par boss, présent dans audio.json avec au moins 3 variantes
		assert_bool(audio.has(sound)).is_true()
		assert_int((audio[sound]["files"] as Array).size()).is_greater_equal(3)
		sounds[sound] = true
	assert_int(sounds.size()).is_equal(BOSSES.size())


func test_attack_feel_settings_name_known_bosses_and_stay_in_range() -> void:
	for key: String in (BossImpactFx.settings().get("attacks", {}) as Dictionary):
		var cfg: Dictionary = BossImpactFx.settings()["attacks"][key]
		assert_bool(BOSSES.has(key.get_slice(".", 0))).is_true()
		assert_float(float(cfg.get("trauma", 0.0))).is_between(0.0, 1.0)
		assert_float(float(cfg.get("radius_m", 30.0))).is_greater(0.0)


func test_disc_impact_light_and_air_shock_stay_inside_the_hit_zone() -> void:
	# Arrange
	var world := _world()
	var radius := 4.0
	# Act
	BossImpactFx.disc(world, Vector3(2.0, 0.0, 3.0), radius, "contremaitre", "pilon")
	# Assert : aucune flaque colorée Fx.ring ; lumière ≤ 1,2 × rayon ; déformation de l'air au rayon exact
	assert_array(world.find_children("*", "", true, false).filter(func(n: Node) -> bool:
		return n.has_meta(&"fx_ring"))).is_empty()
	for lamp: OmniLight3D in world.find_children("*", "OmniLight3D", true, false):
		assert_float(lamp.omni_range).is_less_equal(radius * 1.2 + 0.001)
	for mi: MeshInstance3D in world.find_children("*", "MeshInstance3D", true, false):
		if mi.scale != Vector3.ONE:
			assert_float(mi.scale.x).is_less_equal(radius + 0.001)


func test_wave_stays_full_while_it_still_hits() -> void:
	# Arrange
	var world := _world()
	var wave := ShockwaveFx.make(world, Vector3.ZERO, 12.0, 1.0, 0.54)
	# Act : 95 % du trajet, la vague frappe encore à pleine bande (BossRules.ring_hits)
	ShockwaveFx.advance(wave, 11.5, 0.95, 0.016)
	# Assert (audit P0-7 : l'ancienne vague était à 20 % de sa crête ici)
	var mat := wave.material_override as ShaderMaterial
	assert_float(float(mat.get_shader_parameter("fade"))).is_equal(1.0)


func test_wave_band_is_exactly_the_hit_band_and_cheap_to_draw() -> void:
	# Arrange / Act
	var world := _world()
	var wave := ShockwaveFx.make(world, Vector3.ZERO, 16.0, 1.2, 0.54, "ferraille")
	var mat := wave.material_override as ShaderMaterial
	# Assert : demi-largeur du shader = demi-bande qui frappe ; ruban de quelques milliers de triangles (P1-12)
	assert_float(float(mat.get_shader_parameter("half_width"))).is_equal_approx(0.6, 0.0001)
	var tris := (wave.mesh as ArrayMesh).surface_get_array_len(0) / 3 if (wave.mesh as ArrayMesh).surface_get_format(0) \
			& Mesh.ARRAY_FORMAT_INDEX == 0 else (wave.mesh as ArrayMesh).surface_get_array_index_len(0) / 3
	assert_int(tris).is_less(6000)
	assert_bool(wave.is_in_group(&"fx")).is_true()


func test_a_colour_argument_makes_a_low_harmless_dust_wave() -> void:
	# Arrange / Act : appel des morts de boss (couleur au lieu d'une signature)
	var world := _world()
	var wave := ShockwaveFx.make(world, Vector3.ZERO, 8.0, 1.0, 0.5, Color("#6E655C"))
	ShockwaveFx.advance(wave, 7.9, 0.99, 0.016)
	var mat := wave.material_override as ShaderMaterial
	# Assert : crête basse (P1-21) et effacée en fin de trajet
	assert_float(float(mat.get_shader_parameter("height"))).is_less(0.5)
	assert_float(float(mat.get_shader_parameter("fade"))).is_less(0.1)


func test_boss_impact_events_pass_the_network_check() -> void:
	# Arrange
	var world := _world()
	BossImpactFx.sector(world, Vector3.ZERO, 0.0, PI * 0.5, 14.0, "astrarique", "dial")
	BossImpactFx.rect(world, Vector3.ZERO, Vector3.FORWARD, 9.0, 5.0, "grand_recycleur", "press")
	var events: Array = []
	for n: Node in world.find_children("*", "", true, false):
		if n.has_meta(&"fx_event"):
			var e: Array = n.get_meta(&"fx_event")
			events.append([EventBatch.E_FX, e[0], e[1]])
	# Act / Assert
	assert_int(events.size()).is_equal(2)
	for e: Array in events:
		assert_bool(EventBatch.valid(e)).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_FX, "disc", [auto_free(Node.new())]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_FX, "explode", [Vector3.ZERO]])).is_false()


func test_boss_attacks_no_longer_use_the_generic_slam_or_flat_light_pools() -> void:
	# Regression (audit P0-1, P0-6) : impacts propres à chaque boss, à la taille exacte de leur zone
	for path: String in BOSS_FILES:
		var src := FileAccess.get_file_as_string(path)
		assert_int(src.count("\"boss_slam\"")).is_equal(0)
		assert_int(src.count("Fx.ring(")).is_less_equal(1)   # l'éclosion d'un œuf de la Mère-Crachat (petit, 1,6 m)


## P1-20 : l'onde finale du pilon naît sous le boss ; le coup de talon qui la lance est discret (pas de second son, secousse sous celle du pilon)
func test_pilon_stomp_is_silent_and_softer_than_the_final_pilon() -> void:
	var stomp := BossImpactFx.attack_cfg("contremaitre", "pilon_stomp")
	var final := BossImpactFx.attack_cfg("contremaitre", "pilon_final")
	assert_bool(stomp.is_empty()).is_false()
	assert_str(str(stomp.get("sound", "x"))).is_equal("")
	assert_float(float(stomp.get("trauma", 1.0))).is_less(float(final.get("trauma", 0.0)))


## P2-28 : les gros impacts laissent un cratère sombre au rayon exact de la zone ; les petits n'en laissent pas
func test_big_impacts_leave_a_crater_the_size_of_the_zone() -> void:
	# Arrange
	var world := _world()
	var radius := 4.5
	# Act
	BossImpactFx.disc(world, Vector3(1.0, 0.0, -2.0), radius, "contremaitre", "leap")
	BossImpactFx.disc(world, Vector3(8.0, 0.0, 8.0), 2.0, "contremaitre", "pilon")
	# Assert
	var craters := world.find_children("*", "Decal", true, false)
	assert_int(craters.size()).is_equal(1)
	var d := craters[0] as Decal
	assert_float(d.size.x).is_equal_approx(radius * 2.0, 0.001)
	var c := d.modulate
	assert_float(maxf(c.r, maxf(c.g, c.b)) - minf(c.r, minf(c.g, c.b))).is_less(0.1)   # désaturé
	assert_float(c.v).is_less(0.3)                                                    # sombre


func test_craters_are_capped() -> void:
	var world := _world()
	var cap := int((BossImpactFx.settings().get("crater", {}) as Dictionary).get("max", 6))
	for i in cap + 3:
		BossImpactFx.crater(world, Vector3(float(i), 0.0, 0.0), 2.0)
	await get_tree().process_frame
	assert_int(world.find_children("*", "Decal", true, false).size()).is_less_equal(cap)


## Captures du 2026-12-13 : les éclats des émetteurs en anneau sortaient à la taille du maillage de base (boîtes de 1 m
## rouges ou noires en plein écran) ; ils doivent garder la taille des gerbes (`FxBursts.PRESETS > size`)
func test_ring_emitters_keep_burst_particle_size() -> void:
	# Arrange
	var world := _world()
	# Act
	BossImpactFx.disc(world, Vector3.ZERO, 4.0, "grand_recycleur", "claws")
	var wave := ShockwaveFx.make(world, Vector3.ZERO, 12.0, 1.0, 0.6, "ferraille")
	# Assert
	var parts := world.find_children("*", "GPUParticles3D", true, false)
	assert_int(parts.size()).is_greater(0)
	for p: GPUParticles3D in parts:
		var pm := p.process_material as ParticleProcessMaterial
		if p.draw_pass_1 is BoxMesh:
			assert_float(pm.scale_max).is_less_equal(0.3)
	assert_object(wave).is_not_null()
