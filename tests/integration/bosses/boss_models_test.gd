extends GdUnitTestSuite
## Modèles 3D des boss (GDD Boss scriptés § Modèles, animations et sons) : chaque boss porte son modèle riggé, le
## modèle a un clip et un son pour chaque attaque de `bosses.json`, et la dépouille survit au boss.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossModel := preload("res://src/gameplay/bosses/boss_model.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const BossDoorArrival := preload("res://src/vfx/boss_door_arrival.gd")

const BOSSES := ["contremaitre", "mere_crachat", "astrarique", "grand_recycleur"]
## Clips que tout modèle de boss doit avoir, en plus de windup_<attaque> et attack_<attaque>.
const COMMON_CLIPS := ["idle", "intro", "phase", "stunned", "hit", "death"]
## Clips sans son propre : le repos est muet, la marche joue `bos_<id>_step`.
const SILENT_CLIPS := ["idle", "move"]
const SFX_DIR := "res://assets/audio/sfx/"
## Budget d'un boss (ADR-0012 : un boss compte comme plusieurs ennemis, jamais plus de 50 000 triangles).
const MAX_TRIANGLES := 50000

var arena: Node
var wm: Node


var _saved_seed := 0


func before_test() -> void:
	# Graine de partie fixe : sans elle, MatchServer.start() retire une graine au hasard (MatchSettings.seed = 0) et le
	# Rng.begin_match(11) ci-dessous est écrasé, d'où des déroulés différents d'un lancement à l'autre (2026-11-21).
	_saved_seed = MatchSettings.seed
	MatchSettings.seed = 11
	Rng.begin_match(11)
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")


func after_test() -> void:
	MatchSettings.seed = _saved_seed
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _spawn(boss_id: String) -> Node3D:
	wm.call("_spawn_boss", boss_id, 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	await get_tree().physics_frame
	return boss


func _clips(boss_id: String) -> Array:
	var cfg: Dictionary = (GameData.get_domain("bosses")[boss_id] as Dictionary)["model"]
	var model: Node = auto_free(BossModel.scene_for(cfg).instantiate())
	var anim := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	# Clips prêtés (model.clip_alias), ajoutés au lancement comme le fait boss_model.gd
	BossModel.add_clip_aliases(anim, cfg.get("clip_alias", {}))
	return Array(anim.get_animation_list())


@warning_ignore("integer_division")
func _triangles(root: Node) -> int:
	var total := 0
	for mi: Node in root.find_children("*", "MeshInstance3D", true, false):
		var mesh := (mi as MeshInstance3D).mesh
		for s in mesh.get_surface_count():
			var arrays := mesh.surface_get_arrays(s)
			var index: Variant = arrays[Mesh.ARRAY_INDEX]
			total += (index as PackedInt32Array).size() / 3 if index != null \
					else (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size() / 3
	return total


func test_every_boss_model_has_a_clip_for_each_attack_and_state() -> void:
	var all := GameData.get_domain("bosses")
	var missing: Array[String] = []
	for boss_id: String in BOSSES:
		var clips := _clips(boss_id)
		var wanted: Array = COMMON_CLIPS.duplicate()
		for attack: String in (all[boss_id] as Dictionary)["attacks"]:
			wanted.append("windup_" + attack)
			wanted.append("attack_" + attack)
		for clip: String in wanted:
			if not clips.has(clip):
				missing.append("%s : %s" % [boss_id, clip])
	assert_array(missing).is_empty()


func test_every_boss_clip_has_its_sound_event_and_file() -> void:
	var events: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))["events"]
	var all := GameData.get_domain("bosses")
	var missing: Array[String] = []
	for boss_id: String in BOSSES:
		var names: Array = _clips(boss_id).filter(func(c: String) -> bool: return not SILENT_CLIPS.has(c))
		if float(((all[boss_id] as Dictionary)["model"] as Dictionary).get("step_interval", 0.0)) > 0.0:
			names.append("step")
		for clip: String in names:
			var event := "bos_%s_%s" % [boss_id, clip]
			if not events.has(event):
				missing.append(event)
				continue
			for file: String in (events[event] as Dictionary)["files"]:
				if not FileAccess.file_exists(SFX_DIR + file):
					missing.append(file)
	assert_array(missing).is_empty()


func test_looped_attack_clips_of_the_data_exist_in_the_model() -> void:
	var all := GameData.get_domain("bosses")
	for boss_id: String in BOSSES:
		var clips := _clips(boss_id)
		for clip: String in ((all[boss_id] as Dictionary)["model"] as Dictionary).get("loops", []):
			assert_bool(clips.has(clip)).override_failure_message("%s : boucle %s absente" % [boss_id, clip]).is_true()


func test_boss_models_stay_within_the_triangle_budget() -> void:
	for boss_id: String in BOSSES:
		var cfg: Dictionary = (GameData.get_domain("bosses")[boss_id] as Dictionary)["model"]
		var model: Node = auto_free(BossModel.scene_for(cfg).instantiate())
		var count := _triangles(model)
		assert_int(count).override_failure_message("%s : %d triangles" % [boss_id, count]).is_between(2000, MAX_TRIANGLES)


func test_spawned_boss_wears_its_model_and_hides_its_primitives() -> void:
	for boss_id: String in BOSSES:
		# Act : scène posée telle quelle (l'Astrarique n'apparaît pas par le gestionnaire de vagues de l'arène)
		var boss := (load("res://src/gameplay/bosses/%s.tscn" % boss_id) as PackedScene).instantiate() as Node3D
		arena.add_child(boss)
		await get_tree().physics_frame
		await get_tree().process_frame
		await get_tree().process_frame
		# Assert : le modèle est là, animé, et reçoit le liseré de préparation
		var model := boss.get_node_or_null("Body/Model")
		assert_object(model).override_failure_message(boss_id).is_not_null()
		assert_object(model.get("player")).is_not_null()
		# Arrivée (2026-12-04) : le boss sort de terre au repos, le clip d'entrée part à l'impact
		var arrival := model.get("arrival") as Object
		assert_object(arrival).is_not_null()
		# Porte de forge (2026-12-11) : le Contremaître qui enfonce une porte joue le clip que la mise en scène demande
		var expected := "idle"
		if arrival.get_script() == BossDoorArrival:
			expected = str((arrival.call("clip_request") as Array)[0])
		assert_str(str(model.get("current"))).override_failure_message(boss_id).is_equal(expected)
		assert_array(boss.get("_model_mats")).is_not_empty()
		assert_object(boss.get("_rim")).is_not_null()
		# Les primitives restent dans la scène (le code de jeu les lit) mais ne sont plus dessinées
		var drawn: Array[String] = []
		for mi: Node in boss.get_node("Body").find_children("*", "MeshInstance3D", true, false):
			if not model.is_ancestor_of(mi) and (mi as MeshInstance3D).layers != 0:
				drawn.append(str(mi.name))
		assert_array(drawn).override_failure_message("%s : primitives encore dessinées %s" % [boss_id, drawn]).is_empty()
		boss.queue_free()
		await get_tree().process_frame


func test_model_follows_the_boss_from_intro_to_its_first_telegraph() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	var model := boss.get_node("Body/Model")
	# Act : l'entrée en scène se termine, le boss choisit puis prépare une attaque
	var seen: Array[String] = []
	# Fenêtre élargie (2026-11-21) : avant sa première attaque, le boss se repositionne parfois (clip « move »), ce qui
	# retarde le premier télégraphe ; 400 ticks ne suffisaient pas toujours (test instable, 2 échecs sur 4). Le modèle
	# change de clip dans _process (images affichées) : on l'observe donc à chaque image, jusqu'à ≈ 13 s de jeu.
	for i in 1200:
		await get_tree().process_frame
		var clip := str(model.get("current"))
		if not seen.has(clip):
			seen.append(clip)
		# Porte de forge : les coups dans la porte jouent aussi windup_/attack_ ; on attend la sortie de l'entrée
		if clip.begins_with("attack_") and int(boss.get("state")) != 0:
			break
	# Assert
	assert_array(seen).contains(["intro"])
	var why := "clips vus %s ; état du boss %s ; PV %s" % [seen, boss.get("state"), boss.get("health")]
	assert_bool(seen.any(func(c: String) -> bool: return c.begins_with("windup_"))).override_failure_message(why).is_true()
	assert_bool(seen.any(func(c: String) -> bool: return c.begins_with("attack_"))).override_failure_message(why).is_true()


func test_corpse_outlives_the_boss_and_plays_death() -> void:
	# Arrange
	var boss := await _spawn("mere_crachat")
	var model := boss.get_node("Body/Model")
	var world := boss.get_parent()
	# Act
	boss.call("_die", true)
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert : la dépouille a quitté le boss (qui va être libéré), elle est dans « Depouilles » et joue `death`
	assert_bool(is_instance_valid(model)).is_true()
	assert_bool(boss.is_ancestor_of(model)).is_false()
	assert_str(str(model.get_parent().name)).is_equal("Depouilles")
	assert_object(model.get_parent().get_parent()).is_same(world)
	assert_str(str(model.get("current"))).is_equal("death")


func test_model_states_match_the_boss_state_machine() -> void:
	# boss_model.gd recopie l'énumération State de boss_base.gd (un preload croisé serait un cycle) : même ordre exigé
	var states: Dictionary = (load("res://src/gameplay/bosses/boss_base.gd") as Script).get_script_constant_map()["State"]
	var model: Dictionary = (BossModel as Script).get_script_constant_map()
	assert_int(states.size()).is_equal(8)
	for state: String in states:
		assert_int(int(model.get(state, -1))).override_failure_message("état %s" % state).is_equal(int(states[state]))


func test_glow_material_brightens_during_the_telegraph() -> void:
	for boss_id: String in BOSSES:
		# Arrange
		var boss := (load("res://src/gameplay/bosses/%s.tscn" % boss_id) as PackedScene).instantiate() as Node3D
		arena.add_child(boss)
		await get_tree().physics_frame
		var model := boss.get_node("Body/Model")
		var glow: Array = model.get("_glow_mats")
		var rest := float(((GameData.get_domain("bosses")[boss_id] as Dictionary)["model"] as Dictionary)["glow"])
		# Assert : le modèle a bien un matériau lumineux, à l'éclat de repos des données
		assert_array(glow).override_failure_message("%s : aucun matériau lumineux" % boss_id).is_not_empty()
		assert_float((glow[0] as BaseMaterial3D).emission_energy_multiplier).is_equal_approx(rest, 0.001)
		# Act : fin de préparation
		boss.set_physics_process(false)
		boss.set("_windup", 1.0)
		boss.set("_state_ticks", 60)   # 1 s à 60 Hz : la préparation est finie
		model.call("_pulse_glow", BossModel.WINDUP)
		# Assert
		assert_float((glow[0] as BaseMaterial3D).emission_energy_multiplier).is_greater(rest * 2.0)
		boss.queue_free()
		await get_tree().process_frame


func test_two_bosses_of_the_same_kind_do_not_share_materials() -> void:  # mutateur Double Boss
	# Arrange
	var scene := load("res://src/gameplay/bosses/contremaitre.tscn") as PackedScene
	var first := scene.instantiate() as Node3D
	var second := scene.instantiate() as Node3D
	arena.add_child(first)
	arena.add_child(second)
	await get_tree().physics_frame
	# Act
	var mats_a: Array = first.get("_model_mats")
	var mats_b: Array = second.get("_model_mats")
	var glow_a: Array = first.get_node("Body/Model").get("_glow_mats")
	var glow_b: Array = second.get_node("Body/Model").get("_glow_mats")
	# Assert : le flash de l'un n'allume pas l'autre
	assert_array(mats_a).is_not_empty()
	for m: Variant in mats_a:
		assert_bool(mats_b.has(m)).is_false()
	for m: Variant in glow_a:
		assert_bool(glow_b.has(m)).is_false()


func test_boss_freed_right_after_dying_leaves_no_corpse_behind() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	var model := boss.get_node("Body/Model")
	var world := boss.get_parent()
	# Act : le boss disparaît avant la fin de la frame (fin de partie, changement de scène)
	boss.call("_die", true)
	boss.free()
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert : la dépouille est partie avec lui, rien ne traîne
	assert_bool(is_instance_valid(model)).is_false()
	var holder := world.get_node_or_null("Depouilles")
	assert_int(holder.get_child_count() if holder != null else 0).is_equal(0)


## Audit visuel 2026-12-03, lot 7 : le boss n'a plus un reflet uniforme « plastique ». Son matériau peint porte des
## cartes rugosité/métal et relief cuites (tools/blender/pbr_bake.py), que le rendu peint garde telles quelles.
func test_boss_painted_material_keeps_its_baked_pbr_maps() -> void:
	for boss_id: String in BOSSES:
		# Arrange / Act
		var boss := (load("res://src/gameplay/bosses/%s.tscn" % boss_id) as PackedScene).instantiate() as Node3D
		arena.add_child(boss)
		await get_tree().process_frame
		# Assert
		var pbr: Array = (boss.get("_model_mats") as Array).filter(func(m: BaseMaterial3D) -> bool: return PaintedLook.is_pbr(m))
		assert_array(pbr).override_failure_message("%s : aucun matériau PBR" % boss_id).is_not_empty()
		for m: BaseMaterial3D in pbr:
			assert_object(m.normal_texture).override_failure_message(boss_id).is_not_null()
			assert_float(m.metallic).override_failure_message(boss_id).is_equal(1.0)
			assert_float(m.roughness).override_failure_message(boss_id).is_equal(1.0)
		boss.queue_free()
		await get_tree().process_frame

