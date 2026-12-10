extends GdUnitTestSuite
## Couvre : Chantier 3 (2026-11-14) — ennemis riggés et animés (GDD IA ennemie, « States and Transitions » ;
## ADR-0005 présentation locale ; ADR-0012 budget). Modèles : tools/blender/build_enemies.py.

const Rng := preload("res://src/core/rng.gd")
const EnemyShapes := preload("res://src/gameplay/enemies/enemy_shapes.gd")
const Animator := preload("res://src/gameplay/enemies/enemy_animator.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const FAUCHEUR := "res://src/gameplay/enemies/enemy.tscn"
## Budget d'un ennemi riggé (consigne du Chantier 3) : triangles et matériaux.
const MAX_TRIS := 6000
const MAX_SURFACES := 3


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(7)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


## Tous les modèles riggés : procéduraux (build_enemies.py) et Tripo (rig_ennemis_tripo.py).
func _rigged_paths() -> Dictionary:
	var out := {}
	for id: String in EnemyShapes.RIGGED_MODELS:
		out[id] = EnemyShapes.RIGGED_MODELS[id]
	for id: String in EnemyShapes.TRIPO_MODELS:
		out[id + " (tripo)"] = EnemyShapes.TRIPO_MODELS[id]
	return out


func test_each_rigged_model_has_a_skeleton_and_the_six_clips() -> void:
	var paths := _rigged_paths()
	for id: String in paths:
		var scene := load(paths[id]) as PackedScene
		assert_object(scene).override_failure_message("modèle riggé manquant : " + id).is_not_null()
		var model: Node = auto_free(scene.instantiate())
		assert_object(model.find_child("*", true, false) as Node).is_not_null()
		assert_int(model.find_children("*", "Skeleton3D", true, false).size()) \
			.override_failure_message("pas de Skeleton3D : " + id).is_equal(1)
		var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		assert_object(player).override_failure_message("pas d'AnimationPlayer : " + id).is_not_null()
		for clip: String in Animator.CLIPS:
			assert_bool(player.has_animation(clip)).override_failure_message("%s : clip %s absent" % [id, clip]).is_true()


func test_each_rigged_model_fits_the_budget() -> void:
	var paths := _rigged_paths()
	for id: String in paths:
		var model: Node = auto_free((load(paths[id]) as PackedScene).instantiate())
		var tris := 0
		var surfaces := 0
		for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
			surfaces += mi.mesh.get_surface_count()
			for s in mi.mesh.get_surface_count():
				var arrays := mi.mesh.surface_get_arrays(s)
				var index: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
				tris += index.size() / 3 if not index.is_empty() else (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size() / 3
		assert_int(tris).override_failure_message("%s : %d triangles" % [id, tris]).is_less_equal(MAX_TRIS)
		assert_int(surfaces).override_failure_message("%s : %d matériaux" % [id, surfaces]).is_less_equal(MAX_SURFACES)


func test_rigged_model_is_preferred_and_static_model_kept_as_fallback() -> void:
	for id: String in EnemyShapes.RIGGED_MODELS:
		assert_bool(ResourceLoader.exists(EnemyShapes.MODELS[id])).is_true()
		var expected: String = EnemyShapes.TRIPO_MODELS[id] \
			if EnemyShapes.tripo_models_enabled() and EnemyShapes.TRIPO_MODELS.has(id) else EnemyShapes.RIGGED_MODELS[id]
		assert_str(EnemyShapes.model_scene(id).resource_path).is_equal(expected)


func test_clip_follows_ai_phase() -> void:
	assert_str(Animator.clip_for(P.SPAWN, 0.0, "")).is_equal("idle")
	assert_str(Animator.clip_for(P.MOVE, 3.0, "idle")).is_equal("move")
	assert_str(Animator.clip_for(P.MOVE, 0.0, "move")).is_equal("idle")
	assert_str(Animator.clip_for(P.WINDUP, 0.0, "move")).is_equal("attack_windup")
	assert_str(Animator.clip_for(P.ACTIVE, 14.0, "attack_windup")).is_equal("attack")
	assert_str(Animator.clip_for(P.DEAD, 0.0, "move")).is_equal("death")


func test_attack_keeps_playing_during_recovery_then_idle() -> void:
	assert_str(Animator.clip_for(P.RECOVER, 0.0, "attack")).is_equal("attack")
	assert_str(Animator.clip_for(P.RECOVER, 0.0, "")).is_equal("idle")


func test_hit_reaction_never_hides_the_telegraph() -> void:
	assert_bool(Animator.hit_allowed(P.MOVE)).is_true()
	assert_bool(Animator.hit_allowed(P.RECOVER)).is_true()
	assert_bool(Animator.hit_allowed(P.WINDUP)).is_false()
	assert_bool(Animator.hit_allowed(P.ACTIVE)).is_false()


func test_exploding_petard_leaves_no_corpse() -> void:
	assert_bool(Animator.leaves_corpse("petard", P.WINDUP)).is_false()
	assert_bool(Animator.leaves_corpse("petard", P.ACTIVE)).is_false()
	assert_bool(Animator.leaves_corpse("petard", P.MOVE)).is_true()
	assert_bool(Animator.leaves_corpse("faucheur", P.ACTIVE)).is_true()


func test_enemy_gets_the_animator_and_plays_idle() -> void:
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	var e := (load(FAUCHEUR) as PackedScene).instantiate() as Node3D
	world.add_child(e)
	var holder := e.get_node("Body/Model")
	assert_object(holder.get_script()).is_same(Animator)
	var player := holder.get("player") as AnimationPlayer
	assert_object(player).is_not_null()
	assert_str(player.current_animation).is_equal("idle")
	assert_bool(player.get_animation("idle").loop_mode == Animation.LOOP_LINEAR).is_true()


func test_enemy_still_dies_and_is_freed_and_corpse_cleans_up() -> void:
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	var e := (load(FAUCHEUR) as PackedScene).instantiate() as Node3D
	world.add_child(e)
	await get_tree().physics_frame
	var died := [false]
	e.connect("died", func(_x: Node3D) -> void: died[0] = true)
	e.call("_die", true)
	assert_bool(died[0]).is_true()
	assert_bool(e.is_in_group("enemy")).is_false()
	await get_tree().create_timer(0.45).timeout
	assert_bool(is_instance_valid(e)).override_failure_message("l'ennemi doit être libéré comme avant").is_false()
	var corpse := world.get_node_or_null("Depouilles/Depouille")
	assert_object(corpse).override_failure_message("la dépouille joue la mort").is_not_null()
	assert_int(corpse.find_children("*", "CollisionObject3D", true, false).size()).is_equal(0)
	await get_tree().create_timer(2.6).timeout
	assert_object(world.get_node_or_null("Depouilles/Depouille")).override_failure_message("dépouille non libérée").is_null()
