# Retour AAA de Juan David du 2026-12-10 (« la flaque feu n'est pas bien ») : les zones au sol (flaque de
# l'Incendiaire, explosion de l'Instable, flaques et impacts d'acide de la Mère-Crachat) passent par un effet en couches
# (`FxGroundZone`) : sol peint, particules continues, lumière qui vacille, air qui tremble ; naissance et fin animées ;
# budget de zones riches et de lumières ; visuel local jamais répliqué.
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const FxGroundZone := preload("res://src/vfx/aaa/fx_ground_zone.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")
const HazardScript := preload("res://src/gameplay/enemies/hazard.gd")

## Couleurs posées par le jeu (enemy_base.gd : Incendiaire, Instable ; mere_crachat.gd : impact et flaque d'acide)
const INCENDIAIRE := Color(1.0, 0.5, 0.1)
const INSTABLE := Color(0.35, 0.7, 1.0)
const MORTIER := Color(0.45, 1.0, 0.35)
const FLAQUE_ACIDE := Color(0.12, 0.42, 0.12)
## Particules de zones au plus, toutes les zones riches pleines (budget du 2026-12-10 ; s'ajoute aux 700 des planches)
const ZONE_BUDGET := 450


func before_test() -> void:
	FxGroundZone.override_cfg = {}
	FxGroundZone.reset_counters()
	FxFlipbooks.override_cfg = {}
	FxFreeze.reset()


func after_test() -> void:
	FxGroundZone.override_cfg = {}
	FxGroundZone.reset_counters()
	FxFlipbooks.override_cfg = {}
	FxFreeze.reset()


func _cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("zones", {})


func _host() -> Node3D:
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	return host


func _hazard(host: Node3D, values: Dictionary) -> Node3D:
	var hz: Node3D = HazardScript.new()
	for k: String in values:
		hz.set(k, values[k])
	host.add_child(hz)
	return hz


func _zones(host: Node) -> Array:
	return host.get_children().filter(func(n: Node) -> bool: return n.get_script() == FxGroundZone)


func test_kind_is_read_from_the_zone_colour_and_its_aliases() -> void:
	# Arrange
	var palette := DangerPalette.config()
	# Act / Assert : orange → feu, bleu → foudre, vert acide des tirs → acide, flaque sombre (alias) → acide
	assert_str(FxGroundZone.kind_of(INCENDIAIRE, palette)).is_equal("fire")
	assert_str(FxGroundZone.kind_of(INSTABLE, palette)).is_equal("lightning")
	assert_str(FxGroundZone.kind_of(MORTIER, palette)).is_equal("acid")
	assert_str(FxGroundZone.kind_of(FLAQUE_ACIDE, palette)).is_equal("acid")
	assert_str(FxGroundZone.kind_of(Color.WHITE, palette)).is_empty()
	assert_str(FxGroundZone.kind_of(Color("#E0331F"), palette)).is_empty()   # rouge du corps à corps : aucun


func test_every_kind_has_ground_layers_light_and_textures() -> void:
	# Arrange
	var c := _cfg()
	# Act / Assert
	for path: String in [str(c.get("ground_tex", "")), str(c.get("atlas_tex", "")), str(c.get("noise_tex", ""))]:
		assert_bool(ResourceLoader.exists(path)).override_failure_message("texture absente : " + path).is_true()
	for k: String in FxGroundZone.KINDS:
		var kc := FxGroundZone.kind_cfg(k)
		assert_bool(kc.has("ground")).override_failure_message(k).is_true()
		assert_bool(kc.has("light")).override_failure_message(k).is_true()
		assert_int((kc.get("layers", []) as Array).size()).override_failure_message(k).is_greater_equal(2)
		assert_float(float(kc.get("birth_s", 0.0))).is_greater(0.0)
		assert_float(float(kc.get("death_s", 0.0))).is_greater(0.0)


func test_layer_amount_follows_area_caps_and_quality() -> void:
	# Arrange
	var layer := {"per_m2": 2.0, "min": 3, "max": 16}
	# Act / Assert : surface × densité, bornée ; moitié en qualité basse ; rien sous la qualité demandée
	assert_int(FxGroundZone.layer_amount(layer, 1.5, 2)).is_equal(14)
	assert_int(FxGroundZone.layer_amount(layer, 5.0, 2)).is_equal(16)
	assert_int(FxGroundZone.layer_amount(layer, 0.2, 2)).is_equal(3)
	assert_int(FxGroundZone.layer_amount(layer, 1.5, 0)).is_equal(7)
	assert_int(FxGroundZone.layer_amount({"min_quality": 2}, 1.5, 1)).is_equal(0)


func test_worst_case_zone_particles_stay_within_budget() -> void:
	# Arrange : toutes les zones riches au plus gros genre, couches au plafond
	var worst := 0
	for k: String in FxGroundZone.KINDS:
		var n := 0
		for l: Dictionary in FxGroundZone.kind_cfg(k).get("layers", []):
			n += int(l.get("max", 16))
		worst = maxi(worst, n)
	# Act
	var total := worst * int(_cfg().get("max_rich", 8))
	# Assert
	assert_int(total).is_less_equal(ZONE_BUDGET)
	assert_int(int(_cfg().get("max_lights", 4))).is_less_equal(4)


func test_envelope_rises_at_birth_and_falls_at_the_end() -> void:
	assert_float(FxGroundZone.envelope(0.15, -1.0, 0.3, 0.6)).is_equal_approx(0.5, 0.001)
	assert_float(FxGroundZone.envelope(5.0, -1.0, 0.3, 0.6)).is_equal_approx(1.0, 0.001)
	assert_float(FxGroundZone.envelope(5.0, 0.3, 0.3, 0.6)).is_equal_approx(0.5, 0.001)
	assert_float(FxGroundZone.envelope(5.0, 0.6, 0.3, 0.6)).is_equal_approx(0.0, 0.001)


func test_fire_pool_gets_layers_hides_its_disc_and_stays_local() -> void:
	# Arrange : flaque de l'affixe Incendiaire, active tout de suite
	var host := _host()
	var hz := _hazard(host, {"radius": 1.5, "warn_time": 0.0, "duration": 5.0, "dps": 0.0, "color": INCENDIAIRE})
	# Act
	hz._physics_process(0.016)
	# Assert
	var zones := _zones(host)
	assert_int(zones.size()).is_equal(1)
	var fx: Node3D = zones[0]
	assert_str(str(fx.get("kind"))).is_equal("fire")
	assert_bool(fx.is_in_group(&"fx")).is_true()
	assert_bool(fx.has_meta(FxGroundZone.LOCAL_META)).is_true()
	assert_object(fx.get("ground")).is_not_null()
	assert_object(fx.get("light")).is_not_null()
	var emitters: Array = fx.get("emitters")
	assert_int(emitters.size()).is_equal((FxGroundZone.kind_cfg("fire")["layers"] as Array).size())
	for p: GPUParticles3D in emitters:
		assert_bool(p.is_in_group(FxFreeze.GROUP)).is_true()   # suit l'arrêt sur image
	assert_bool((hz.get("_disc") as Node3D).visible).is_false()
	hz.free()


func test_pool_end_plays_the_fade_then_frees_the_effect() -> void:
	# Arrange
	var host := _host()
	var hz := _hazard(host, {"radius": 1.5, "warn_time": 0.0, "duration": 0.1, "dps": 0.0, "color": INCENDIAIRE})
	hz._physics_process(0.016)
	var fx: Node3D = _zones(host)[0]
	# Act : la flaque s'éteint
	hz._physics_process(0.2)
	await get_tree().process_frame
	# Assert : l'effet survit à la zone le temps de sa fin, émetteurs coupés, compteurs libérés
	assert_bool(is_instance_valid(fx)).is_true()
	assert_bool(fx.call("is_ending")).is_true()
	for p: GPUParticles3D in fx.get("emitters"):
		assert_bool(p.emitting).is_false()
	assert_int(FxGroundZone.rich_alive()).is_equal(0)
	assert_int(FxGroundZone.lights_alive()).is_equal(0)
	# La fin dure `death_s` + la vie des particules, puis le nœud part
	fx._process(10.0)
	fx._process(10.0)
	await get_tree().process_frame
	assert_bool(is_instance_valid(fx)).is_false()


func test_lightning_burst_charges_during_the_warning_then_bursts() -> void:
	# Arrange : explosion de l'affixe Instable
	var host := _host()
	var hz := _hazard(host, {"radius": 3.5, "warn_time": 0.8, "burst_damage": 1.0, "color": INSTABLE})
	# Act : mi-avertissement (l'effet naît à la première image, pas dans `_ready`)
	hz._physics_process(0.4)
	var fx: Node3D = _zones(host)[0]
	var mat := (fx.get("ground") as MeshInstance3D).material_override as ShaderMaterial
	# Assert
	assert_float(float(mat.get_shader_parameter("charge"))).is_equal_approx(0.5, 0.01)
	# Act : l'éclat
	hz._physics_process(0.5)
	# Assert : brûlure posée, gerbe d'étincelles relancée, fin programmée
	assert_float(float(mat.get_shader_parameter("after"))).is_equal(1.0)
	var sparks := (fx.get("emitters") as Array).filter(func(p: GPUParticles3D) -> bool: return bool(p.get_meta(&"on_burst")))
	assert_int(sparks.size()).is_greater(0)
	assert_bool((sparks[0] as GPUParticles3D).emitting).is_true()
	fx.free()


func test_lightning_charge_is_born_where_the_caller_places_the_zone() -> void:
	# Arrange : comme les appelants, la position est posée APRÈS add_child (régression du 2026-12-10 : l'effet naissait
	# au centre de l'arène, d'où un arc géant qui partait vers la caméra)
	var host := _host()
	var hz := _hazard(host, {"radius": 3.0, "warn_time": 0.8, "burst_damage": 1.0, "color": INSTABLE})
	var where := Vector3(7.0, 0.0, -4.0)
	hz.global_position = where
	# Act
	hz._physics_process(0.1)
	# Assert : un seul effet, au pied de la zone
	var zones := _zones(host)
	assert_int(zones.size()).is_equal(1)
	var fx: Node3D = zones[0]
	var gap := Vector2(fx.global_position.x - where.x, fx.global_position.z - where.z).length()
	assert_float(gap).is_less(0.01)
	fx.free()


func test_rich_zones_and_lights_are_capped() -> void:
	# Arrange : plafonds bas injectés
	var c := _cfg().duplicate(true)
	c["max_rich"] = 2
	c["max_lights"] = 1
	FxGroundZone.override_cfg = c
	var host := _host()
	# Act : quatre flaques
	var made: Array = []
	for i in 4:
		made.append(FxGroundZone.create(host, Vector3(i * 4.0, 0.0, 0.0), 1.5, INCENDIAIRE, "fire"))
	# Assert : deux riches (une seule avec lumière), les autres au sol peint seul
	assert_int(FxGroundZone.rich_alive()).is_equal(2)
	assert_int(FxGroundZone.lights_alive()).is_equal(1)
	assert_int((made[3].get("emitters") as Array).size()).is_equal(0)
	assert_object(made[3].get("ground")).is_not_null()
	for fx: Node in made:
		fx.free()
	assert_int(FxGroundZone.rich_alive()).is_equal(0)


func test_disabled_zones_fall_back_to_the_flipbook_flames() -> void:
	# Arrange : rendu d'origine (zones coupées)
	FxGroundZone.override_cfg = {"enabled": false}
	var host := _host()
	var hz := _hazard(host, {"radius": 1.5, "warn_time": 0.0, "duration": 5.0, "dps": 0.0, "color": INCENDIAIRE})
	# Act
	hz._physics_process(0.016)
	# Assert : aucun effet en couches, le disque reste
	assert_int(_zones(host).size()).is_equal(0)
	assert_bool((hz.get("_disc") as Node3D).visible).is_true()
	hz.free()
	var root: Node = get_tree().current_scene if get_tree().current_scene != null else host
	if root.has_meta(FxFlipbooks.POOL_META):
		(root.get_meta(FxFlipbooks.POOL_META) as Node).free()
		root.remove_meta(FxFlipbooks.POOL_META)


func test_quality_low_drops_the_optional_layers_and_the_haze() -> void:
	# Arrange
	var host := _host()
	# Act
	var low := FxGroundZone.create(host, Vector3.ZERO, 1.5, INCENDIAIRE, "fire", 0)
	var high := FxGroundZone.create(host, Vector3(5, 0, 0), 1.5, INCENDIAIRE, "fire", 2)
	# Assert
	assert_int((low.get("emitters") as Array).size()).is_less((high.get("emitters") as Array).size())
	assert_object(low.get("haze")).is_null()
	assert_object(high.get("haze")).is_not_null()
	low.free()
	high.free()
