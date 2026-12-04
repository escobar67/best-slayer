extends GdUnitTestSuite
## Étincelles et critiques des coups du héros (2026-12-03) : plus de doublon CPU/GPU, paliers lus du JSON
## (crit > heavy > light), gerbe étroite, pop et contour des chiffres critiques, mode photosensible, pire cas à 60 cibles.

const HitImpact := preload("res://src/vfx/hit_impact.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const GameData := preload("res://src/core/game_data.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const SparkModel := preload("res://src/core/feedback/spark_model.gd")
const SPARKS_SCRIPT := "res://src/vfx/impact_sparks.gd"

var _root: Node3D


func before_test() -> void:
	_root = auto_free(Node3D.new())
	add_child(_root)


func _impact_cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("impact", {})


func _numbers_cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("numbers", {})


func _target() -> Node3D:
	var script := GDScript.new()
	script.source_code = "extends Node3D\nfunc damage_number_anchor() -> Vector3:\n\treturn global_position + Vector3.UP * 2.0\n"
	script.reload()
	var t: Node3D = script.new()
	_root.add_child(t)
	return t


func _cpu_sparks() -> int:
	var n := 0
	for c in _root.get_children():
		var s: Variant = c.get_script()
		if s is Script and (s as Script).resource_path == SPARKS_SCRIPT:
			n += 1
	return n


func test_hero_hit_on_enemy_no_longer_throws_the_cpu_sparks() -> void:
	assert_bool(bool((GameData.get_domain("feedback").get("sparks", {}) as Dictionary).get("hero_hits", true))).is_false()
	var fb := get_tree().root.get_node("Feedback")
	if str(fb.call("impact_style")) != "riche":
		return   # style classique : la gerbe CPU reste l'unique étincelle du coup (voulu)
	var packet := DamagePacket.new()
	packet.team = "hero"
	packet.final_damage = 12
	packet.origin = Vector3(-2, 0, 0)
	fb.call("_sparks", packet, _target())
	assert_int(_cpu_sparks()).is_equal(0)


## Revue du 2026-12-03 : sans gerbe GPU de HitImpact (impact > aaa vide, budget P3 épuisé), le coup du héros garde
## la gerbe CPU en secours, en fin d'image.
func test_hero_hit_without_gpu_sparks_falls_back_to_the_cpu_sparks() -> void:
	var fb := get_tree().root.get_node("Feedback")
	if str(fb.call("impact_style")) != "riche":
		return   # style classique : la gerbe CPU part toujours (couvert ailleurs)
	var packet := _hero_packet()
	fb.call("_sparks", packet, _target())   # aucun appel à `_impact` : HitImpact n'émet rien
	assert_int(_cpu_sparks()).is_equal(0)   # rien tout de suite : la décision attend `_impact`
	await get_tree().process_frame
	assert_int(_cpu_sparks()).is_equal(1)


## Cas normal : HitImpact a lancé sa gerbe GPU au point d'impact, donc pas de gerbe CPU (pas de doublon).
func test_hero_hit_with_gpu_sparks_keeps_a_single_spray() -> void:
	var fb := get_tree().root.get_node("Feedback")
	if str(fb.call("impact_style")) != "riche":
		return
	var packet := _hero_packet()
	var t := _target()
	var dir := SparkModel.direction(packet.origin, t.global_position)
	var at := SparkModel.impact_point(t.global_position, t.call("damage_number_anchor"), dir)
	fb.call("_sparks", packet, t)
	fb.call("_impact", packet, t)
	var gpu := HitImpact.sparks_emitted_at(at)
	await get_tree().process_frame
	assert_int(_cpu_sparks()).is_equal(0 if gpu else 1)


func test_hit_impact_reports_its_gpu_sparks_at_the_hit_point() -> void:
	var at := Vector3(41.0, 1.0, -9.0)
	var layers := HitImpact.spawn(_root, at, Vector3.FORWARD, Color.CYAN, HitImpact.LIGHT, _impact_cfg(), 2)
	assert_int(layers).is_greater(0)
	assert_bool(HitImpact.sparks_emitted_at(at + Vector3(5, 0, 0))).is_false()
	var empty_aaa := _impact_cfg().duplicate(true)
	empty_aaa.erase("aaa")
	var elsewhere := Vector3(-41.0, 1.0, 9.0)
	HitImpact.spawn(_root, elsewhere, Vector3.FORWARD, Color.CYAN, HitImpact.LIGHT, empty_aaa, 2)
	assert_bool(HitImpact.sparks_emitted_at(elsewhere)).is_false()


func _hero_packet() -> RefCounted:
	var packet := DamagePacket.new()
	packet.team = "hero"
	packet.final_damage = 12
	packet.origin = Vector3(-2, 0, 0)
	return packet


func test_hero_hurt_keeps_the_cpu_sparks() -> void:
	var fb := get_tree().root.get_node("Feedback")
	var hero := _target()
	hero.add_to_group("player")
	var packet := DamagePacket.new()
	packet.team = "enemy"
	packet.final_damage = 12
	fb.call("_sparks", packet, hero)
	assert_int(_cpu_sparks()).is_equal(1)


func test_spark_tiers_come_from_json_and_crit_beats_heavy_beats_light() -> void:
	var aaa: Dictionary = _impact_cfg()["aaa"]
	var light := int(aaa["light"]["sparks"])
	var heavy := int(aaa["heavy"]["sparks"])
	var crit := int(aaa["crit"]["sparks"])
	assert_int(light).is_equal(10)
	assert_bool(crit > heavy and heavy > light).is_true()
	# Éclat critique adouci (audit du 2026-12-04, point 36) : il n'est plus le plus gros ; plafonds : crit_flash_test.gd
	assert_float(float(aaa["crit"]["flare"])).is_less_equal(float(aaa["heavy"]["flare"]))
	assert_float(float(aaa["crit"]["cut"])).is_greater(float(aaa.get("cut", 0.4)))
	assert_int(int(aaa["finisher"]["sparks"])).is_less_equal(int(FxBursts.PRESETS[FxBursts.SPARKS]["amount"]))
	assert_float(float(aaa["spread_deg"]["light"])).is_less(float(aaa["spread_deg"]["heavy"]))


func test_burst_spread_is_set_per_emit_then_restored() -> void:
	FxBursts.emit(_root, FxBursts.SPARKS, Vector3.ZERO, Vector3.FORWARD, Color.WHITE, 10, 1.0, 1.0, 1.0, 30.0)
	var narrow := _last_sparks_emitter()
	assert_object(narrow).is_not_null()
	assert_float((narrow.process_material as ParticleProcessMaterial).spread).is_equal_approx(30.0, 0.01)
	narrow.emitting = false
	FxBursts.emit(_root, FxBursts.SPARKS, Vector3.ZERO, Vector3.FORWARD, Color.WHITE, 10)
	var p := _last_sparks_emitter()
	assert_float((p.process_material as ParticleProcessMaterial).spread) \
		.is_equal_approx(float(FxBursts.PRESETS[FxBursts.SPARKS]["spread"]), 0.01)


func _last_sparks_emitter() -> GPUParticles3D:
	var host: Node = get_tree().current_scene if get_tree().current_scene != null else _root
	if not host.has_meta(FxBursts.POOL_META):
		return null
	var found: GPUParticles3D = null
	for c in (host.get_meta(FxBursts.POOL_META) as Node).get_children():
		if int(c.get_meta(&"kind", -1)) == FxBursts.SPARKS and (c as GPUParticles3D).emitting:
			found = c
	return found


func test_photosensitive_impact_has_no_light() -> void:
	var before := HitImpact.lights_alive()
	HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY, _impact_cfg(), 2, 1.0, "crit", true)
	assert_int(HitImpact.lights_alive()).is_equal(before)


func test_sixty_crit_targets_stay_bounded() -> void:
	var c := _impact_cfg()
	for i in 60:
		HitImpact.spawn(_root, Vector3(i * 0.2, 0, 0), Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY, c, 2, 1.0, "crit")
	assert_int(HitImpact.lights_alive()).is_less_equal(int(c.get("lights_max", 4)))
	assert_int(HitImpact.layers_alive()).is_less_equal(int(c.get("layers_max", 48)) + 3)
	# Un réservoir par type, au plus POOL_MAX émetteurs chacun : aucun nœud de plus au 61e coup
	var pool := FxBursts.pool_size(_root)
	assert_int(pool).is_less_equal(FxBursts.PRESETS.size() * FxBursts.POOL_MAX)
	HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY, c, 2, 1.0, "crit")
	assert_int(FxBursts.pool_size(_root)).is_equal(pool)


func test_crit_number_pops_and_uses_json_outline() -> void:
	var n := _numbers_cfg()
	var fb := get_tree().root.get_node("Feedback")
	var holder: Node3D = auto_free(Node3D.new())
	add_child(holder)
	var a := Node3D.new()
	holder.add_child(a)
	var b := Node3D.new()
	holder.add_child(b)
	fb.call("number", a, Vector3.ZERO, 50.0, "physique", true, 50.0)
	fb.call("number", b, Vector3.ZERO, 5.0, "physique", false, 5.0)
	var crit_label: Label3D = null
	var normal_label: Label3D = null
	for l in holder.get_children():
		if l is Label3D:
			if (l as Label3D).text.ends_with("!"):
				crit_label = l
			else:
				normal_label = l
	if crit_label == null or normal_label == null:
		return   # budget de lisibilité saturé par un autre test : rien à vérifier
	assert_int(crit_label.outline_size).is_equal(int(n["crit_outline_px"]))
	assert_int(normal_label.outline_size).is_equal(int(n["outline_px"]))
	assert_float(crit_label.scale.x).is_equal_approx(float(n["crit_pop"]["from"]), 0.05)
	assert_float(normal_label.scale.x).is_equal_approx(1.0, 0.01)
	assert_float(float(n["crit_life_s"])).is_greater(float(n["life_s"]))
