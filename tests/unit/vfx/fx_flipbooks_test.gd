# Audit AAA 2026-12-09, constat 16 : bibliothèque de planches animées (feedback.json > flipbooks), shader commun à
# érosion d'alpha, six effets refaits (coup, finisher, mort, dash, orbe, explosion) et gel des particules pendant
# l'arrêt sur image (hitstop_freeze > particles).
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const FeedbackService := preload("res://src/core/feedback_service.gd")

## Les six effets les plus vus, refaits en premier (audit)
const SIX := ["hit_light", "hit_finisher", "death", "dash", "explosion"]
## Plafond des particules vivantes de toute la bibliothèque (réservoirs pleins + orbes) : borne du budget annoncé
const BUDGET_PARTICLES := 700


func before_test() -> void:
	FxFlipbooks.override_cfg = {}
	FxFreeze.reset()


func after_test() -> void:
	FxFlipbooks.override_cfg = {}
	FxFreeze.reset()


func _cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("flipbooks", {})


func test_library_has_between_15_and_20_sheets_that_all_load_as_8x8_grids() -> void:
	# Arrange
	var sheets: Dictionary = _cfg().get("sheets", {})
	# Act / Assert
	assert_int(sheets.size()).is_between(15, 20)
	for id: String in sheets:
		var tex := FxFlipbooks.texture(id)
		assert_object(tex).override_failure_message("planche absente : " + id).is_not_null()
		assert_int(tex.get_width()).is_equal(tex.get_height())
		assert_int(tex.get_width() % 8).is_equal(0)
		assert_bool(tex.get_width() in [512, 1024]).is_true()


func test_every_layer_points_to_a_known_sheet_and_fits_its_emitter() -> void:
	# Arrange
	var sheets: Dictionary = _cfg().get("sheets", {})
	var effects: Dictionary = _cfg().get("effects", {})
	# Act / Assert
	for name: String in effects:
		for l: Dictionary in effects[name]:
			var id := str(l.get("sheet", ""))
			assert_bool(sheets.has(id)).override_failure_message("%s : planche %s inconnue" % [name, id]).is_true()
			assert_int(int(l.get("count", 1))).is_less_equal(int((sheets[id] as Dictionary).get("amount", 6)))


func test_the_six_most_seen_effects_exist_with_particles() -> void:
	for name: String in SIX + ["hit_heavy", "hit_crit"]:
		assert_int(FxFlipbooks.particles_of(name)).override_failure_message(name).is_greater(0)
	assert_bool((_cfg().get("orb", {}) as Dictionary).has("core")).is_true()


func test_hit_tier_picks_its_flipbook_effect() -> void:
	assert_str(HitImpact.flipbook_effect(HitImpact.LIGHT)).is_equal("hit_light")
	assert_str(HitImpact.flipbook_effect(HitImpact.HEAVY)).is_equal("hit_heavy")
	assert_str(HitImpact.flipbook_effect(HitImpact.HEAVY, "finisher")).is_equal("hit_finisher")
	assert_str(HitImpact.flipbook_effect(HitImpact.LIGHT, "crit")).is_equal("hit_crit")
	assert_str(HitImpact.flipbook_effect(HitImpact.AREA, "crit")).is_equal("hit_area")


func test_dash_layers_stay_below_half_the_hero_height() -> void:
	# Arrange : règle « le héros jamais couvert à plus de 50 % par ses propres effets »
	var cover: Dictionary = _cfg().get("hero_cover", {})
	var top := float(cover.get("max_top_m", 0.0))
	# Assert : le plafond lui-même ne dépasse pas la moitié du héros, et chaque couche reste dessous
	assert_float(top).is_less_equal(float(cover.get("hero_height_m", 1.8)) * 0.5)
	for l: Dictionary in FxFlipbooks.layers("dash"):
		var size_max := float((l.get("size", [1.0, 1.0]) as Array)[1])
		assert_float(float(l.get("up", 0.0)) + size_max * 0.5).is_less_equal(top)


func test_hero_effects_fade_in_front_of_the_hero_but_enemy_effects_do_not() -> void:
	# Arrange : un coup du héros et une explosion ennemie
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	var hero: Node3D = auto_free(Node3D.new())
	add_child(hero)
	hero.global_position = Vector3(4, 0, -2)
	FxFlipbooks.play(host, "hit_light", Vector3.ZERO, Vector3.FORWARD, Color.CYAN)
	FxFlipbooks.play(host, "explosion", Vector3(10, 0, 0), Vector3.UP, Color("#FF8A1F"))
	# Act
	FxFlipbooks.set_hero(hero)
	# Assert
	var fade := float((_cfg()["hero_cover"] as Dictionary)["fade"])
	assert_float(fade).is_greater(0.0)
	for p in _emitters(host):
		var m := p.material_override as ShaderMaterial
		var mine := m in FxFlipbooks.hero_materials()
		var hf: Variant = m.get_shader_parameter("hero_fade")   # jamais réglé = défaut du shader, 0
		assert_float(float(hf) if hf != null else 0.0).is_equal(fade if mine else 0.0)
		if mine:
			assert_vector(m.get_shader_parameter("hero_pos") as Vector3).is_equal(Vector3(4, 0, -2))
	assert_bool(FxFlipbooks.hero_materials().is_empty()).is_false()
	_free_pool(host)


func test_worst_case_particle_count_stays_within_budget() -> void:
	# Arrange
	var c := _cfg()
	var sheets: Dictionary = c.get("sheets", {})
	var orb: Dictionary = c.get("orb", {})
	# Act : tous les réservoirs pleins et le plafond d'orbes atteint
	var total := 0
	for id: String in sheets:
		total += int(c.get("pool_max", 8)) * int((sheets[id] as Dictionary).get("amount", 6))
	total += int(orb.get("max_alive", 24)) * (int((orb["core"] as Dictionary).get("count", 1)) +
		int((orb["trail"] as Dictionary).get("count", 8)))
	for name: String in c.get("loops", {}):   # émetteurs en boucle (vortex du portail de la Faille, un à la fois)
		total += int((c["loops"][name] as Dictionary).get("count", 1))
	# Assert
	assert_int(total).is_less_equal(BUDGET_PARTICLES)


func test_play_reads_count_life_and_color_from_data() -> void:
	# Arrange : configuration injectée (aucune valeur en dur dans le code de l'effet)
	var base := _cfg()
	FxFlipbooks.override_cfg = {
		"enabled": true, "pool_max": 2, "sheets": {"smoke_puff": base["sheets"]["smoke_puff"]},
		"effects": {"essai": [{"sheet": "smoke_puff", "count": 3, "life_s": 0.7, "color": "#FF8A1F", "size": [2.0, 2.0]}]},
	}
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	# Act
	var sent := FxFlipbooks.play(host, "essai", Vector3(1, 0, 2), Vector3.FORWARD, Color.BLUE)
	# Assert
	assert_int(sent).is_equal(3)
	var p := _emitters(host)[0]
	assert_float(p.lifetime).is_equal_approx(0.7, 0.001)
	assert_int(p.amount).is_equal(3)
	var pm := p.process_material as ParticleProcessMaterial
	assert_str(pm.color.to_html(false)).is_equal(Color("#FF8A1F").to_html(false))
	assert_float(pm.scale_max).is_equal_approx(2.0, 0.001)
	assert_bool(p.is_in_group(FxFreeze.GROUP)).is_true()
	_free_pool(host)


func test_pool_is_capped_and_overflow_is_dropped() -> void:
	# Arrange
	var base := _cfg()
	FxFlipbooks.override_cfg = {
		"enabled": true, "pool_max": 2, "sheets": {"impact_star": base["sheets"]["impact_star"]},
		"effects": {"essai": [{"sheet": "impact_star", "count": 1, "life_s": 1.0}]},
	}
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	# Act : cinq demandes alors que les émetteurs émettent encore
	var sent := 0
	for i in 5:
		sent += FxFlipbooks.play(host, "essai", Vector3(i, 0, 0), Vector3.UP, Color.WHITE)
	# Assert
	assert_int(FxFlipbooks.pool_size(host)).is_equal(2)
	assert_int(sent).is_equal(2)
	_free_pool(host)


func test_disabled_library_draws_nothing() -> void:
	FxFlipbooks.override_cfg = {"enabled": false, "sheets": {}, "effects": {}}
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	assert_int(FxFlipbooks.play(host, "death", Vector3.ZERO, Vector3.UP, Color.WHITE)).is_equal(0)


func test_freeze_speed_rules() -> void:
	var c := {"particles": true, "particle_speed": 0.0, "spare_frames": 1}
	assert_float(FxFreeze.speed_for(false, 10, 20, c)).is_equal(1.0)
	assert_float(FxFreeze.speed_for(true, 10, 20, c)).is_equal(0.0)
	assert_float(FxFreeze.speed_for(true, 19, 20, c)).is_equal(1.0)   # lancé par le coup qui gèle
	assert_float(FxFreeze.speed_for(true, 10, 20, {"particles": false})).is_equal(1.0)


func test_hitstop_freezes_live_particles_then_releases_them() -> void:
	# Arrange : un émetteur lancé bien avant le coup
	var svc: Node = auto_free(FeedbackService.new())
	add_child(svc)
	svc.set_process(false)
	svc.enabled = true
	var p: GPUParticles3D = auto_free(GPUParticles3D.new())
	add_child(p)
	FxFreeze.mark(p)
	p.set_meta(FxFreeze.META_FRAME, Engine.get_process_frames() - 30)
	var body: Node3D = auto_free(Node3D.new())
	add_child(body)
	# Act : arrêt sur image, puis une image du service
	svc.hitstop(100, [body])
	svc._process(0.016)
	# Assert : figé
	assert_float(p.speed_scale).is_equal(0.0)
	# Act : fin du gel
	FxFreeze.update(get_tree(), false, svc.cfg.get("hitstop_freeze", {}))
	svc.release_all(false)
	# Assert
	assert_float(p.speed_scale).is_equal(1.0)


func test_effect_launched_by_the_freezing_hit_still_plays() -> void:
	# Arrange
	var p: GPUParticles3D = auto_free(GPUParticles3D.new())
	add_child(p)
	FxFreeze.mark(p)   # lancé à cette image
	# Act
	FxFreeze.update(get_tree(), true, {"particles": true, "particle_speed": 0.0, "spare_frames": 1})
	# Assert
	assert_float(p.speed_scale).is_equal(1.0)


func _emitters(host: Node) -> Array[GPUParticles3D]:
	var out: Array[GPUParticles3D] = []
	var root: Node = get_tree().current_scene if get_tree().current_scene != null else host
	var holder := root.get_meta(FxFlipbooks.POOL_META) as Node
	for c in holder.get_children():
		out.append(c as GPUParticles3D)
	return out


func _free_pool(host: Node) -> void:
	var root: Node = get_tree().current_scene if get_tree().current_scene != null else host
	if root.has_meta(FxFlipbooks.POOL_META):
		(root.get_meta(FxFlipbooks.POOL_META) as Node).free()
		root.remove_meta(FxFlipbooks.POOL_META)


## Lot 2 de l'audit AAA (2026-12-10) : la fumée grise non éclairée, plus claire que l'arène de nuit, faisait des nappes
## de coton qui couvraient la mêlée. Une fumée de combat reste sombre (luminance sRGB ≤ 0,4) et à moitié transparente
## au plus (alpha ≤ 0,75). Les poussières du dash, au ras du sol, ne sont pas concernées.
const COMBAT_SMOKE_EFFECTS := ["hit_heavy", "hit_crit", "hit_finisher", "death", "explosion"]
const SMOKE_SHEETS := ["smoke_puff", "smoke_trail"]
const SMOKE_MAX_LUMA := 0.4
const SMOKE_MAX_ALPHA := 0.75


func test_combat_smoke_stays_dark_and_half_transparent() -> void:
	# Arrange
	var effects: Dictionary = _cfg()["effects"]
	var checked := 0
	for effect: String in COMBAT_SMOKE_EFFECTS:
		for l: Dictionary in effects[effect]:
			if not str(l.get("sheet", "")) in SMOKE_SHEETS:
				continue
			# Act
			var c := Color(str(l.get("color", "#FFFFFF")))
			var luma := 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
			# Assert
			assert_float(luma).override_failure_message("%s : fumée trop claire (%.2f)" % [effect, luma]) \
				.is_less_equal(SMOKE_MAX_LUMA)
			assert_float(float(l.get("alpha", 1.0))).override_failure_message("%s : fumée trop opaque" % effect) \
				.is_less_equal(SMOKE_MAX_ALPHA)
			checked += 1
	assert_int(checked).is_greater_equal(COMBAT_SMOKE_EFFECTS.size())


func test_explosion_smoke_is_lit_by_its_fire_at_birth() -> void:
	# Arrange
	var smoke: Dictionary = {}
	for l: Dictionary in _cfg()["effects"]["explosion"]:
		if str(l.get("sheet", "")) == "smoke_puff":
			smoke = l
	# Assert : la lueur orange du feu sous la fumée s'éteint avant la moitié de sa vie
	assert_bool(smoke.has("underglow")).is_true()
	assert_float(float(smoke.get("underglow_energy", 0.0))).is_greater(0.0)
	assert_float(float(smoke.get("underglow_until", 1.0))).is_less_equal(0.5)


func test_underglow_layer_drives_the_shader_and_photosensitive_mode_halves_it() -> void:
	# Arrange : configuration injectée
	var base := _cfg()
	FxFlipbooks.override_cfg = {
		"enabled": true, "pool_max": 4, "photosensitive_energy": 0.5, "sheets": {"smoke_puff": base["sheets"]["smoke_puff"]},
		"effects": {"lueur_lot2": [{"sheet": "smoke_puff", "count": 1, "life_s": 0.5, "color": "#2B2522",
			"underglow": "#FF7A24", "underglow_energy": 2.0, "underglow_until": 0.4}],
			"sans_lueur_lot2": [{"sheet": "smoke_puff", "count": 1, "life_s": 0.5}]},
	}
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	# Act
	FxFlipbooks.play(host, "lueur_lot2", Vector3.ZERO, Vector3.FORWARD, Color.WHITE, 1.0, 2, false)
	FxFlipbooks.play(host, "lueur_lot2", Vector3.ZERO, Vector3.FORWARD, Color.WHITE, 1.0, 2, true)
	FxFlipbooks.play(host, "sans_lueur_lot2", Vector3.ZERO, Vector3.FORWARD, Color.WHITE)
	# Assert
	var energies: Array[float] = []
	for p in _emitters(host):
		var m := p.material_override as ShaderMaterial
		energies.append(float(m.get_shader_parameter("underglow_energy")) if m.get_shader_parameter("underglow_energy") != null else 0.0)
	energies.sort()
	assert_array(energies).is_equal([0.0, 1.0, 2.0])
	_free_pool(host)


# Juge visuel PvP du 2026-12-16 : « arc orange plat au sol, croissants plats » (Pétard, cadeau empoisonné). L'explosion
# ne pose plus aucune planche à plat sur le sol (billboard 2) : souffle en volume (flammes, poussière face caméra).
func test_explosion_has_no_flat_layer_on_the_ground() -> void:
	var sheets: Dictionary = _cfg()["sheets"]
	for l: Dictionary in _cfg()["effects"]["explosion"]:
		var s: Dictionary = sheets[str(l["sheet"])]
		assert_int(int(s.get("billboard", 0))).override_failure_message(
			"couche « %s » posée à plat au sol" % l["sheet"]).is_not_equal(2)
