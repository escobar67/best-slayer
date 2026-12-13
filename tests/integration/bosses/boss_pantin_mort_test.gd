extends GdUnitTestSuite
## Retour de Juan David du 2026-12-13 (« toujours buggé », « les doigts du crapaud buggent », « la mort n'est
## toujours pas naturelle ») : à la mort, un pantin physique de Godot (boss_ragdoll.gd, `model.ragdoll`) fait
## s'affaisser le corps sur le sol de l'arène. Couché : bassin bas, aucun os sous le sol, pieds posés, immobile.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossRagdoll := preload("res://src/gameplay/bosses/boss_ragdoll.gd")

## Temps laissé au corps pour tomber et se poser (s), au-delà de `ragdoll.at_s`.
const SETTLE_S := 7.0
## Tolérance de pénétration dans le sol (m) : Jolt laisse quelques centimètres.
const FLOOR_TOLERANCE := 0.15
## Centre du bassin d'un corps couché (m, monde), par boss : assis ou debout il est bien plus haut.
const LYING_HIPS_MAX := {"mere_crachat": 1.3, "grand_recycleur": 1.6}
## Hauteur maximale (m) du bas de chaque pied : doigts posés, pas dressés en l'air.
const FOOT_LOW_MAX := 0.35

const INTRO_STATE := 0
const INTRO_TIME_SCALE := 6.0
const INTRO_MAX_FRAMES := 1200

var arena: Node
var wm: Node
var _saved_seed := 0


func before_test() -> void:
	_saved_seed = MatchSettings.seed
	MatchSettings.seed = 11
	Rng.begin_match(11)
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")


func after_test() -> void:
	Engine.time_scale = 1.0
	MatchSettings.seed = _saved_seed
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _fall(boss_id: String) -> Dictionary:
	wm.call("_spawn_boss", boss_id, 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	await get_tree().physics_frame
	Engine.time_scale = INTRO_TIME_SCALE
	var frames := 0
	while int(boss.get("state")) == INTRO_STATE and frames < INTRO_MAX_FRAMES:
		await get_tree().physics_frame
		frames += 1
	Engine.time_scale = 1.0
	boss.global_position = Vector3(0.0, boss.global_position.y, 0.0)
	await get_tree().physics_frame
	var model := boss.get_node("Body/Model") as Node3D
	var rag: Dictionary = (GameData.get_domain("bosses")[boss_id] as Dictionary)["model"]["ragdoll"]
	boss.call("_die", true)
	for i in int(ceilf((float(rag["at_s"]) + SETTLE_S) * Engine.physics_ticks_per_second)):
		get_tree().paused = false
		await get_tree().physics_frame
	var sim := model.find_child(BossRagdoll.SIM_NAME, true, false) as PhysicalBoneSimulator3D
	if sim == null:
		return {}
	var out := BossRagdoll.probe(sim)
	var feet := {}
	for b: Node in sim.get_children():
		var pb := b as PhysicalBone3D
		if pb != null and str(pb.name).begins_with("PB_foot"):
			var r := float(pb.get_meta(&"radius_m", 0.0))
			var axis := pb.global_basis.y.normalized() * float(pb.get_meta(&"half_m", 0.0))
			feet[str(pb.name)] = minf((pb.global_position + axis).y, (pb.global_position - axis).y) - r
	out["feet"] = feet
	return out


func test_le_crapaud_mort_s_affaisse_a_plat_sur_le_sol() -> void:
	await _check("mere_crachat")


func test_le_recycleur_mort_bascule_et_se_couche_sur_le_sol() -> void:
	await _check("grand_recycleur")


func _check(boss_id: String) -> void:
	# Act
	var p := await _fall(boss_id)
	print("PANTIN %s %s" % [boss_id, p])
	# Assert
	assert_bool(p.is_empty()).override_failure_message("pas de pantin sous le squelette").is_false()
	assert_float(float(p["low"])).override_failure_message("point bas %.2f m" % float(p["low"])) \
			.is_between(-FLOOR_TOLERANCE, 0.5)
	assert_float(float(p["hips"])).override_failure_message("bassin %.2f m" % float(p["hips"])) \
			.is_less(float(LYING_HIPS_MAX[boss_id]))
	for foot: String in p["feet"]:
		assert_float(float(p["feet"][foot])).override_failure_message("%s à %.2f m" % [foot, float(p["feet"][foot])]) \
				.is_less(FOOT_LOW_MAX)
	assert_bool(bool(p["still"])).override_failure_message("le corps bouge encore").is_true()
