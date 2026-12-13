# Audit AAA 2026-12-09, constat 16 (suite de la PR 292) : les quatre planches restées sans effet (éclair, anneau
# électrique, flamme, vortex de la Faille) sont branchées sur les coups de foudre / feu / Faille du héros, sur les zones
# au sol de foudre (affixe Instable) et de feu (affixe Incendiaire), et sur le portail de la Faille.
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")
const HazardScript := preload("res://src/gameplay/enemies/hazard.gd")
const RiftDirector := preload("res://src/gameplay/events/rift_director.gd")
const FxGroundZone := preload("res://src/vfx/aaa/fx_ground_zone.gd")

## Couleurs posées par le jeu (enemy_base.gd : Instable, Incendiaire ; mere_crachat.gd : flaques d'acide)
const INSTABLE := Color(0.35, 0.7, 1.0)
const INCENDIAIRE := Color(1.0, 0.5, 0.1)
const ACIDE := Color(0.45, 1.0, 0.35)


func before_test() -> void:
	FxFlipbooks.override_cfg = {}
	FxFreeze.reset()


func after_test() -> void:
	FxFlipbooks.override_cfg = {}
	FxGroundZone.override_cfg = {}
	FxGroundZone.reset_counters()
	FxFreeze.reset()


func _cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("flipbooks", {})


func _sheets_of(effect: String) -> Array:
	var out := []
	for l: Dictionary in FxFlipbooks.layers(effect):
		out.append(str(l.get("sheet", "")))
	return out


func test_every_sheet_of_the_library_is_used_by_an_effect_a_loop_or_the_orb() -> void:
	# Arrange
	var c := _cfg()
	var used := {}
	for name: String in c.get("effects", {}):
		for id: String in _sheets_of(name):
			used[id] = true
	for name: String in c.get("loops", {}):
		used[str((c["loops"][name] as Dictionary).get("sheet", ""))] = true
	var orb: Dictionary = c.get("orb", {})
	used[str(orb.get("sheet", ""))] = true
	used[str(orb.get("trail_sheet", ""))] = true
	# Act / Assert : aucune planche orpheline (quatre l'étaient après la PR 292)
	for id: String in c.get("sheets", {}):
		assert_bool(used.has(id)).override_failure_message("planche jamais jouée : " + id).is_true()


func test_each_damage_type_gets_the_sheet_of_its_element() -> void:
	# Act
	var foudre := FxFlipbooks.element_effect("foudre")
	var feu := FxFlipbooks.element_effect("feu")
	var faille := FxFlipbooks.element_effect("faille")
	# Assert
	assert_array(_sheets_of(foudre)).contains(["lightning_bolt"])
	assert_array(_sheets_of(feu)).contains(["flame_tongue"])   # langue de flamme peinte (retour AAA du 2026-12-10)
	assert_array(_sheets_of(faille)).contains(["rift_swirl"])
	assert_str(FxFlipbooks.element_effect("physique")).is_empty()
	# Coups du héros : estompés devant lui comme les autres impacts
	for e: String in [foudre, feu, faille]:
		assert_bool(e in (_cfg().get("hero_effects", []) as Array)).override_failure_message(e).is_true()


func test_zone_effect_is_chosen_by_the_zone_colour() -> void:
	# Arrange
	var palette := DangerPalette.config()
	# Act / Assert : bleu de l'Instable → arcs ; orange de l'Incendiaire → flammes ; acide (tir) → rien
	assert_array(_sheets_of(FxFlipbooks.zone_effect(INSTABLE, palette))).contains(["lightning_bolt"])
	assert_array(_sheets_of(FxFlipbooks.zone_effect(INCENDIAIRE, palette))).contains(["flame_lick"])
	assert_str(FxFlipbooks.zone_effect(ACIDE, palette)).is_empty()


func test_zone_size_follows_the_radius() -> void:
	var ref := float(_cfg().get("zone_ref_radius", 1.5))
	assert_float(FxFlipbooks.zone_size(ref)).is_equal_approx(1.0, 0.001)
	assert_float(FxFlipbooks.zone_size(ref * 2.0)).is_equal_approx(2.0, 0.001)


func test_lightning_burst_zone_launches_lightning_sheets() -> void:
	# Arrange : explosion de l'affixe Instable, sans avertissement ni son
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	var hz: Node3D = HazardScript.new()
	hz.set("radius", 3.5)
	hz.set("warn_time", 0.0)
	hz.set("burst_damage", 1.0)
	hz.set("color", INSTABLE)
	host.add_child(hz)
	# Act
	hz._physics_process(0.016)
	# Assert
	var ids := _pool_sheets(host)
	assert_array(ids).contains(["lightning_bolt", "lightning_ring"])
	_free_pool(host)


func test_fire_pool_relaunches_flames_while_it_burns() -> void:
	# Arrange : flaque de l'affixe Incendiaire, rendu d'origine (sans l'effet en couches du 2026-12-10, qui remplace
	# les relances : voir fx_ground_zone_test.gd)
	FxGroundZone.override_cfg = {"enabled": false}
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	var hz: Node3D = auto_free(HazardScript.new())
	hz.set("radius", 1.5)
	hz.set("warn_time", 0.0)
	hz.set("duration", 5.0)
	hz.set("dps", 0.0)
	hz.set("color", INCENDIAIRE)
	host.add_child(hz)
	var refresh := float(_cfg().get("zone_refresh_s", 0.6))
	# Act : première image active, puis une relance
	hz._physics_process(0.016)
	var first := _pool_sheets(host).size()
	hz._physics_process(refresh + 0.01)
	# Assert
	assert_array(_pool_sheets(host)).contains(["flame_lick"])
	assert_int(_pool_sheets(host).size()).is_greater(first)
	_free_pool(host)


func test_rift_portal_carries_a_looping_vortex_that_follows_the_freeze() -> void:
	# Act
	var root: Node3D = auto_free(RiftDirector.portal_visual(Color("#a45cff")))
	add_child(root)
	# Assert
	var p := root.get_node_or_null("Flipbook_rift_portal") as GPUParticles3D
	assert_object(p).is_not_null()
	assert_str(str(p.get_meta(&"sheet"))).is_equal("rift_swirl")
	assert_bool(p.one_shot).is_false()
	assert_bool(p.local_coords).is_true()
	assert_bool(p.is_in_group(FxFreeze.GROUP)).is_true()
	var loop: Dictionary = _cfg()["loops"]["rift_portal"]
	assert_int(p.amount).is_equal(int(loop["count"]))


func test_ring_layer_emits_on_a_ground_ring_scaled_by_size() -> void:
	# Arrange : couche née sur un anneau au sol (flammes d'une flaque)
	var base := _cfg()
	FxFlipbooks.override_cfg = {"enabled": true, "pool_max": 1, "sheets": {"flame_lick": base["sheets"]["flame_lick"]},
		"effects": {"anneau": [{"sheet": "flame_lick", "count": 1, "life_s": 0.02, "ring": [0.5, 1.0]}]}}
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	# Act
	FxFlipbooks.play(host, "anneau", Vector3.ZERO, Vector3.UP, Color.ORANGE, 1.0, 2, false, 2.0)
	var pm := (_emitters(host)[0].process_material as ParticleProcessMaterial)
	# Assert
	assert_int(pm.emission_shape).is_equal(ParticleProcessMaterial.EMISSION_SHAPE_RING)
	assert_float(pm.emission_ring_radius).is_equal_approx(2.0, 0.001)
	assert_float(pm.emission_ring_inner_radius).is_equal_approx(1.0, 0.001)
	_free_pool(host)


func _emitters(host: Node) -> Array[GPUParticles3D]:
	var out: Array[GPUParticles3D] = []
	var root: Node = get_tree().current_scene if get_tree().current_scene != null else host
	if not root.has_meta(FxFlipbooks.POOL_META):
		return out
	for c in (root.get_meta(FxFlipbooks.POOL_META) as Node).get_children():
		out.append(c as GPUParticles3D)
	return out


func _pool_sheets(host: Node) -> Array:
	var out := []
	for p in _emitters(host):
		out.append(str(p.get_meta(&"sheet")))
	return out


func _free_pool(host: Node) -> void:
	var root: Node = get_tree().current_scene if get_tree().current_scene != null else host
	if root.has_meta(FxFlipbooks.POOL_META):
		(root.get_meta(FxFlipbooks.POOL_META) as Node).free()
		root.remove_meta(FxFlipbooks.POOL_META)
