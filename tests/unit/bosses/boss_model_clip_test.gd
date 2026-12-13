extends GdUnitTestSuite
## Modèles 3D des boss (GDD Boss scriptés § Modèles, animations et sons) : choix du clip d'après l'état du boss.
## Logique pure de `boss_model.gd` : aucun nœud, aucun fichier.

const BossModel := preload("res://src/gameplay/bosses/boss_model.gd")

## États de boss_base.gd (State), dans le même ordre.
enum { INTRO, CHOOSE, WINDUP, ACTIVE, RECOVER, TRANSITION, STUNNED, REPOSITION }

const CLIPS := ["idle", "move", "intro", "windup_hammer", "attack_hammer", "phase", "stunned", "hit", "death"]
const SLOW := 0.1
const FAST := 3.0


func test_each_state_plays_its_own_clip() -> void:
	assert_str(BossModel.clip_for(INTRO, "", SLOW, CLIPS, "", false)).is_equal("intro")
	assert_str(BossModel.clip_for(CHOOSE, "", SLOW, CLIPS, "idle", false)).is_equal("idle")
	assert_str(BossModel.clip_for(CHOOSE, "", FAST, CLIPS, "idle", false)).is_equal("move")
	assert_str(BossModel.clip_for(REPOSITION, "", FAST, CLIPS, "idle", false)).is_equal("move")
	assert_str(BossModel.clip_for(WINDUP, "hammer", SLOW, CLIPS, "idle", false)).is_equal("windup_hammer")
	assert_str(BossModel.clip_for(ACTIVE, "hammer", SLOW, CLIPS, "windup_hammer", false)).is_equal("attack_hammer")
	assert_str(BossModel.clip_for(TRANSITION, "", SLOW, CLIPS, "idle", false)).is_equal("phase")
	assert_str(BossModel.clip_for(STUNNED, "hammer", SLOW, CLIPS, "attack_hammer", false)).is_equal("stunned")


func test_recovery_lets_the_attack_finish_then_returns_to_idle() -> void:
	# Le coup n'est pas fini : on le laisse aller au bout
	assert_str(BossModel.clip_for(RECOVER, "hammer", SLOW, CLIPS, "attack_hammer", false)).is_equal("attack_hammer")
	# Fini : repos (ce modèle n'a pas de clip `recover`)
	assert_str(BossModel.clip_for(RECOVER, "hammer", SLOW, CLIPS, "attack_hammer", true)).is_equal("idle")


func test_recovery_plays_the_open_pose_when_the_model_has_one() -> void:
	var clips := ["idle", "windup_eclipse", "attack_eclipse", "recover"]
	assert_str(BossModel.clip_for(RECOVER, "eclipse", SLOW, clips, "attack_eclipse", true)).is_equal("recover")


func test_attack_without_active_phase_still_plays_its_strike_in_recovery() -> void:
	# Marteau, appel : le boss passe de la préparation à la récupération sans phase active
	assert_str(BossModel.clip_for(RECOVER, "hammer", SLOW, CLIPS, "windup_hammer", false)).is_equal("attack_hammer")


func test_unknown_attack_falls_back_to_idle_instead_of_a_missing_clip() -> void:
	assert_str(BossModel.clip_for(WINDUP, "inconnue", SLOW, CLIPS, "idle", false)).is_equal("idle")
	assert_str(BossModel.clip_for(ACTIVE, "inconnue", SLOW, CLIPS, "idle", false)).is_equal("idle")
	assert_str(BossModel.clip_for(RECOVER, "inconnue", SLOW, CLIPS, "idle", true)).is_equal("idle")


func test_hit_reaction_never_covers_a_telegraph_or_a_strike() -> void:
	assert_bool(BossModel.hit_allowed(CHOOSE)).is_true()
	assert_bool(BossModel.hit_allowed(REPOSITION)).is_true()
	for state: int in [INTRO, WINDUP, ACTIVE, RECOVER, TRANSITION, STUNNED]:
		assert_bool(BossModel.hit_allowed(state)).override_failure_message("état %d" % state).is_false()


func test_model_without_scene_is_ignored() -> void:
	assert_object(BossModel.scene_for({})).is_null()
	assert_object(BossModel.scene_for({"scene": "res://assets/models/bosses/absent.glb"})).is_null()


func test_clip_alias_lends_an_existing_clip_under_the_new_name_without_touching_its_loop() -> void:
	# Arrange : un lecteur avec `move` en boucle
	var anim: AnimationPlayer = auto_free(AnimationPlayer.new())
	var lib := AnimationLibrary.new()
	var move := Animation.new()
	move.loop_mode = Animation.LOOP_LINEAR
	lib.add_animation(&"move", move)
	lib.add_animation(&"idle", Animation.new())
	anim.add_animation_library(&"", lib)
	# Act : `attack_ram` emprunte `move`, `idle` existe déjà, `ghost` n'a pas de source
	var added := BossModel.add_clip_aliases(anim, {"_doc": "x", "attack_ram": "move", "idle": "move", "ghost": "nope"})
	anim.get_animation(&"attack_ram").loop_mode = Animation.LOOP_NONE
	# Assert
	assert_array(added).contains_exactly(["attack_ram"])
	assert_bool(anim.has_animation(&"attack_ram")).is_true()
	assert_bool(anim.has_animation(&"ghost")).is_false()
	assert_int(anim.get_animation(&"move").loop_mode).is_equal(Animation.LOOP_LINEAR)
