extends GdUnitTestSuite
## Cape vivante du Fantassin (2026-11-27) : vraie cape v27 du GLB de jeu + simulation à ressorts
## (`src/gameplay/player/cape_vivante.gd`, `fantassin.json > cape`). Mesures : `tools/qa/cape_measure.gd`.

const MODEL := preload("res://assets/models/characters/chr_fantassin_anim.glb")
const CapeVivante := preload("res://src/gameplay/player/cape_vivante.gd")
const CapeMeasure := preload("res://tools/qa/cape_measure.gd")
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const CHAINS := ["d", "m", "g"]
## Pas de simulation des tests : une image à 60 i/s, la cible du jeu.
const DT := 1.0 / 60.0

var _model: Node3D
var _sk: Skeleton3D
var _snap := {}
var _m: RefCounted
var _cape: Node


func before_test() -> void:
	_model = MODEL.instantiate() as Node3D
	add_child(_model)
	_sk = _model.find_child("Skeleton3D", true, false) as Skeleton3D


func after_test() -> void:
	_model.queue_free()


func _cfg() -> Dictionary:
	var data: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "hero_fantassin")
	return data.get("cape", {})


func _install() -> void:
	var ap := _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	ap.play(HeroAnimator.install_posture(ap))
	_cape = CapeVivante.install(_model, _cfg())
	_m = CapeMeasure.new(_model)
	# Pas fixe (2026-12-02) : le test pilote lui-même l'animation, la cape et le squelette, à `DT` par pas. Au temps
	# réel, la durée des images (charge de la suite complète) changeait le résultat : 1,2 à 1,3 cm de cape dans le corps
	# une fois sur deux en suite complète, jamais seul.
	ap.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
	_sk.modifier_callback_mode_process = Skeleton3D.MODIFIER_CALLBACK_MODE_PROCESS_MANUAL
	_cape.set_process(false)
	# Phase de rafale fixée : en jeu elle est tirée au hasard cosmétique (`Rng.cosmetic()`, différent à chaque lancement)
	_cape.set("_phase", 0.0)
	_sk.skeleton_updated.connect(_on_updated)


## Les ressorts ne s'appliquent que pendant la mise à jour du squelette : on lit les poses dans ce signal.
func _on_updated() -> void:
	if _cape == null:
		return
	var sim: SpringBoneSimulator3D = _cape.get("simulator")
	_snap = {"off": _m.call("joint_offsets", sim), "ang": _m.call("chain_angles", sim)}
	if _want_pen:
		_last_pen = _m.call("penetration")
		_want_pen = false


var _want_pen := false
var _last_pen := {}


## Avance la simulation de `seconds` à pas fixe `DT` (aucun temps réel), le modèle avançant à `speed` m/s vers
## l'avant. Ordre d'une image de jeu : le héros bouge, la cape lit sa vitesse (`process_priority` -100), l'animation
## pose le squelette, puis les ressorts tournent dans la mise à jour différée du squelette. `pen` : mesure la
## pénétration (`CapeMeasure.penetration`) à la dernière mise à jour, résultat dans `res.pen`.
func _run_for(seconds: float, speed: float, pen := false) -> Dictionary:
	# Clip joué comme en jeu : course en mouvement, idle à l'arrêt
	var ap := _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var clip := "run" if speed > 0.0 else "posture/idle"
	if ap.current_animation != clip:
		ap.get_animation(clip).loop_mode = Animation.LOOP_LINEAR
		ap.play(clip, 0.12)
	var res := {"nan": false, "max_off": 0.0, "ang_max": -999.0, "ang_last": 0.0, "pen": {}}
	var fwd := _model.global_basis.z
	var steps := maxi(1, roundi(seconds / DT))
	for k in steps:
		_model.global_position += fwd * speed * DT
		_cape.call("advance", DT)
		ap.advance(DT)
		_last_pen = {}
		_want_pen = pen and k == steps - 1
		_snap = {}
		_sk.advance(DT)
		await get_tree().process_frame
		assert_bool(_snap.has("off")).override_failure_message("pas %d : squelette non mis à jour" % k).is_true()
		if _snap.has("off"):
			for x: float in _snap.off:
				res.nan = res.nan or is_nan(x)
				res.max_off = maxf(res.max_off, x)
			var a: Vector2 = _snap.ang
			res.nan = res.nan or is_nan(a.x)
			res.ang_max = maxf(res.ang_max, a.x)
			res.ang_last = a.x
	res.pen = _last_pen
	return res


func test_glb_has_three_chains_of_four_cape_bones_under_the_hips() -> void:
	var hips := _sk.find_bone("mixamorig_Hips")
	for c: String in CHAINS:
		var parent := hips
		for k in range(1, 5):
			var b := _sk.find_bone("cape_%s_%d" % [c, k])
			assert_int(b).override_failure_message("cape_%s_%d" % [c, k]).is_greater_equal(0)
			assert_int(_sk.get_bone_parent(b)).is_equal(parent)
			parent = b


func test_cape_mesh_is_the_v27_cloth_with_its_own_material_and_budget() -> void:
	var cape := _model.find_child("Cape", true, false) as MeshInstance3D
	assert_object(cape).is_not_null()
	assert_str(cape.mesh.surface_get_material(0).resource_name).is_equal("M27F_CAPE")
	var tris := 0
	for s in cape.mesh.get_surface_count():
		tris += (cape.mesh.surface_get_arrays(s)[Mesh.ARRAY_INDEX] as PackedInt32Array).size() / 3
	assert_int(tris).is_less_equal(2000)
	# Épaisseur : chaque sommet de l'endroit a un double à 7 mm (envers) ; la boîte fait plus que la feuille
	assert_float(cape.mesh.get_aabb().size.z).is_greater(0.05)


func test_install_builds_three_spring_chains_with_leg_collisions() -> void:
	_install()
	assert_object(_cape).is_not_null()
	var sim: SpringBoneSimulator3D = _cape.get("simulator")
	assert_int(sim.setting_count).is_equal(3)
	assert_int(sim.get_child_count()).is_equal((_cfg().collisions as Array).size())
	# Purement visuel : la simulation ne touche que des os de cape
	for i in sim.setting_count:
		for j in sim.get_joint_count(i):
			var b := sim.get_joint_bone(i, j)
			if b >= 0:
				assert_str(_sk.get_bone_name(b)).starts_with("cape_")


func test_disabled_or_missing_config_leaves_the_cape_at_rest() -> void:
	assert_object(CapeVivante.install(_model, {})).is_null()
	var cfg := _cfg().duplicate()
	cfg.enabled = false
	assert_object(CapeVivante.install(_model, cfg)).is_null()


func test_cape_trails_when_running_then_falls_back_when_stopped() -> void:
	_install()
	# Sans le vent du repos (testé à part) : la retombée ne dépend pas du moment de la bouffée
	var calm := _cfg().duplicate(true)
	calm.flutter.idle_gust = 0.0
	calm.flutter.idle_back = 0.0
	_cape.set("_cfg", calm)
	var rest := await _run_for(0.8, 0.0)
	var run := await _run_for(1.0, 7.0)
	var stop := await _run_for(1.5, 0.0)
	assert_bool(rest.nan or run.nan or stop.nan).is_false()
	assert_float(run.ang_max - rest.ang_last).override_failure_message("course %s repos %s" % [run.ang_max, rest.ang_last]) \
		.is_greater(15.0)
	assert_float(absf(stop.ang_last - rest.ang_last)).override_failure_message("arrêt %s" % stop.ang_last).is_less(4.0)
	# Amplitude bornée : aucune articulation à plus de 60 cm de sa place de repos
	assert_float(maxf(run.max_off, stop.max_off)).is_less(0.6)


func test_cape_does_not_go_through_the_body_or_over_the_back_blades() -> void:
	_install()
	# Rejoue la phase de rafale qui a révélé le contact en course.
	_cape.set("_phase", 5.5)
	var at_rest: Dictionary = (await _run_for(0.5, 0.0, true)).pen
	var running: Dictionary = (await _run_for(0.6, 7.0, true)).pen
	for stage: String in ["repos", "course"]:
		var pen := at_rest if stage == "repos" else running
		assert_bool(pen.is_empty()).override_failure_message("%s : pas de mesure" % stage).is_false()
		assert_bool(pen.nan).is_false()
		assert_int(pen.corps_n).override_failure_message("%s : corps %s" % [stage, pen]).is_equal(0)
		assert_float(pen.lames_max_cm).override_failure_message("lames %s" % pen).is_less_equal(1.5)


func test_penetration_probe_sees_points_pushed_under_the_skin_and_a_cape_swung_into_the_leg() -> void:
	# Contrôle de la mesure elle-même (vue échouer avant correction : la grille ne gardait aucun sommet)
	_install()
	var sim: SpringBoneSimulator3D = _cape.get("simulator")
	sim.active = false
	_sk.reset_bone_poses()
	_sk.force_update_all_bone_transforms()
	var inside := _m.call("body_points_inside", 0.02) as PackedVector3Array
	var synth := _m.call("penetration", 0.005, inside) as Dictionary
	assert_int(synth.corps_n).override_failure_message("points enfoncés : %s" % synth).is_greater(inside.size() / 10)
	# Chaîne droite (au-dessus de la cuisse droite) basculée de 80° vers l'avant : elle traverse la cuisse
	var b := _sk.find_bone("cape_d_1")
	var lat := (_sk.get_bone_global_rest(_sk.find_bone("mixamorig_RightArm")).origin
		- _sk.get_bone_global_rest(_sk.find_bone("mixamorig_LeftArm")).origin).normalized()
	var g := _sk.get_bone_global_rest(b)
	g.basis = Basis(lat, deg_to_rad(80.0)) * g.basis
	_sk.set_bone_global_pose(b, g)
	_sk.force_update_all_bone_transforms()
	var pen := _m.call("penetration") as Dictionary
	assert_int(pen.corps_n).override_failure_message("cape dans la cuisse : %s" % pen).is_greater(10)


func test_teleport_resets_the_simulation() -> void:
	_install()
	await _run_for(0.3, 0.0)
	_model.global_position += _model.global_basis.z * 15.0
	var after := await _run_for(0.05, 0.0)
	assert_float(after.max_off).is_less(0.2)
