extends GdUnitTestSuite
## Flash du coup critique (audit du 2026-12-04, point 36) : l'éclat en étoile d'un critique effaçait la cible et le
## héros (`feedback.json > impact > aaa > crit` trop grand et opaque, seuil de lueur de l'arène à 0,95 qui faisait
## baver tout ce qui dépassait à peine le blanc). Plafonds : éclat critique au plus CRIT_FLARE_MAX m et opacité au plus
## CRIT_ALPHA_MAX ; seuil de lueur des arènes au-dessus de 1,0. Les autres effets doivent encore briller.

const HitImpact := preload("res://src/vfx/hit_impact.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const GameData := preload("res://src/core/game_data.gd")

## Plafonds du point 36 (valeurs limites testées : c'est le nombre qui compte)
const CRIT_FLARE_MAX := 1.2
const CRIT_ALPHA_MAX := 0.6
const GLOW_THRESHOLD_MIN := 1.0

var _root: Node3D


func before_test() -> void:
	_root = auto_free(Node3D.new())
	add_child(_root)


func _aaa() -> Dictionary:
	return GameData.get_domain("feedback").get("impact", {}).get("aaa", {})


## Éclat du coup : depuis le constat 16 (2026-12-09), la planche animée `impact_star` remplace l'éclat fixe
## (feedback.json > flipbooks > replace_flare) ; les mêmes plafonds s'appliquent à l'un ou à l'autre.
func _flare_emitter() -> GPUParticles3D:
	var fixed := _emitter(FxBursts.FLARE)
	if fixed != null:
		return fixed
	var host: Node = _root.get_tree().current_scene if _root.get_tree().current_scene != null else _root
	if not host.has_meta(FxFlipbooks.POOL_META):
		return null
	var found: GPUParticles3D = null
	for c in (host.get_meta(FxFlipbooks.POOL_META) as Node).get_children():
		if str(c.get_meta(&"sheet", "")) == "impact_star" and (c as GPUParticles3D).emitting:
			found = c
	return found


func _emitter(kind: int) -> GPUParticles3D:
	var host: Node = _root.get_tree().current_scene if _root.get_tree().current_scene != null else _root
	var holder: Variant = host.get_meta(FxBursts.POOL_META) if host.has_meta(FxBursts.POOL_META) else null
	if holder == null:
		return null
	var found: GPUParticles3D = null
	for c in (holder as Node).get_children():
		if int(c.get_meta(&"kind", -1)) == kind and (c as GPUParticles3D).emitting:
			found = c
	return found


func test_crit_flare_size_and_opacity_are_capped_in_data() -> void:
	var crit: Dictionary = _aaa()["crit"]
	assert_float(float(crit["flare"])).is_less_equal(CRIT_FLARE_MAX)
	assert_float(float(crit.get("flare_alpha", 1.0))).is_less_equal(CRIT_ALPHA_MAX)


func test_spawned_crit_flare_respects_caps() -> void:
	HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY,
		GameData.get_domain("feedback").get("impact", {}), 2, 1.0, "crit")
	var p := _flare_emitter()
	assert_object(p).is_not_null()
	if p == null:
		return
	var pm := p.process_material as ParticleProcessMaterial
	assert_float(pm.scale_max).is_less_equal(CRIT_FLARE_MAX)
	assert_float(pm.color.a).is_less_equal(CRIT_ALPHA_MAX)


func test_light_hit_flare_keeps_full_opacity() -> void:
	# Seul le critique est adouci : un coup de combo garde son éclat plein
	HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.LIGHT,
		GameData.get_domain("feedback").get("impact", {}), 2, 1.0, "")
	var p := _flare_emitter()
	assert_object(p).is_not_null()
	if p != null:
		assert_float((p.process_material as ParticleProcessMaterial).color.a).is_equal_approx(1.0, 0.001)


func test_arena_glow_threshold_above_one() -> void:
	var layout: Dictionary = GameData.get_domain("arena_layout")
	for key in ["lighting_peint", "lighting_peint_jour"]:
		var t := float((layout[key] as Dictionary)["glow_threshold"])
		assert_float(t).override_failure_message("%s.glow_threshold = %s" % [key, t]).is_greater(GLOW_THRESHOLD_MIN)


func test_additive_fx_still_exceed_glow_threshold() -> void:
	# Les éclats et étincelles additifs écrivent energy × couleur (fx_particle.gdshaderinc) : ils restent au-dessus du
	# seuil relevé, donc ils brillent encore
	var layout: Dictionary = GameData.get_domain("arena_layout")
	var worst := maxf(float(layout["lighting_peint"]["glow_threshold"]), float(layout["lighting_peint_jour"]["glow_threshold"]))
	HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY,
		GameData.get_domain("feedback").get("impact", {}), 2, 1.0, "crit")
	for kind in [FxBursts.FLARE, FxBursts.SPARKS]:
		var p := _flare_emitter() if kind == FxBursts.FLARE else _emitter(kind)
		assert_object(p).is_not_null()
		if p == null:
			continue
		var energy := float((p.material_override as ShaderMaterial).get_shader_parameter("energy"))
		assert_float(energy * CRIT_ALPHA_MAX).override_failure_message("type %d : énergie %s" % [kind, energy]).is_greater(worst)
