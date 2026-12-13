extends GdUnitTestSuite
## Retours de Juan David du 2026-12-12 sur le Contremaître (GDD Boss scriptés § Modèles, animations et sons) :
## - « teinte blanchâtre » : la couche de lueur additive des boss Tripo ne reçoit pas le brouillard de l'arène (il
##   s'ajoutait une seconde fois sur le boss seul) ;
## - « il flotte, c'est une statue qui s'est écrasée » : à la mort, un pantin physique (boss_ragdoll.gd) fait tomber
##   le corps de son poids jusqu'au sol ;
## - « il court comme un Golmon », « un vrai lancer » : le GLB porte ses propres clips de course et de lancer.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossModel := preload("res://src/gameplay/bosses/boss_model.gd")
const BossRagdoll := preload("res://src/gameplay/bosses/boss_ragdoll.gd")

## Clips propres au Contremaître depuis le 2026-12-12 (plus de clip prêté pour le Bélier).
const OWN_CLIPS := ["windup_ram", "attack_ram", "windup_hook", "attack_hook"]
## Temps laissé au corps pour tomber et se poser (s), au-delà de `ragdoll.at_s`.
const SETTLE_S := 9.0
## Tolérance de pénétration dans le sol (m) : Jolt laisse quelques centimètres.
const FLOOR_TOLERANCE := 0.15
## Bassin d'un corps couché (m) : à genoux il est vers 3 m, debout à plus de 3,5 m (modèle ×3,15).
const LYING_HIPS_MAX := 2.3

## État INTRO de la machine du boss (boss_base.gd) et accélération pour le passer.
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


func _spawn() -> Node3D:
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	await get_tree().physics_frame
	return boss


## Passe l'entrée par la porte en accéléré : pendant l'intro le modèle est encore derrière la porte, hors du sol.
func _skip_intro(boss: Node3D) -> void:
	Engine.time_scale = INTRO_TIME_SCALE
	var frames := 0
	while int(boss.get("state")) == INTRO_STATE and frames < INTRO_MAX_FRAMES:
		await get_tree().physics_frame
		frames += 1
	Engine.time_scale = 1.0
	assert_int(int(boss.get("state"))).override_failure_message("le boss n'a pas fini son entrée").is_not_equal(INTRO_STATE)


func test_glow_overlay_ignores_the_arena_fog() -> void:
	# Arrange / Act
	var boss := await _spawn()
	var model := boss.get_node("Body/Model") as Node3D
	# Assert : chaque couche additive est hors brouillard
	var overlays := 0
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		var ov := mi.material_overlay as BaseMaterial3D
		if ov == null or ov.blend_mode != BaseMaterial3D.BLEND_MODE_ADD:
			continue
		overlays += 1
		assert_bool(ov.disable_fog).override_failure_message("%s : la lueur additive prend le brouillard" % mi.name) \
				.is_true()
	assert_int(overlays).is_greater(0)


func test_contremaitre_model_has_its_own_run_and_throw_clips() -> void:
	# Arrange
	var cfg: Dictionary = (GameData.get_domain("bosses")["contremaitre"] as Dictionary)["model"]
	var model: Node = auto_free(BossModel.scene_for(cfg).instantiate())
	var anim := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	# Assert : les clips existent dans le GLB lui-même, aucun n'est prêté
	var alias: Dictionary = cfg.get("clip_alias", {})
	for clip: String in OWN_CLIPS:
		assert_bool(anim.has_animation(clip)).override_failure_message("clip %s absent du GLB" % clip).is_true()
		assert_bool(alias.has(clip)).override_failure_message("clip %s encore prêté" % clip).is_false()


func test_dead_contremaitre_falls_and_lies_on_the_floor() -> void:
	# Arrange
	var boss := await _spawn()
	var model := boss.get_node("Body/Model") as Node3D
	var rag: Dictionary = (GameData.get_domain("bosses")["contremaitre"] as Dictionary)["model"]["ragdoll"]
	await _skip_intro(boss)
	# Au centre de l'arène, loin des marches du décor : le corps doit finir sur le sol plat
	boss.global_position = Vector3(0.0, boss.global_position.y, 0.0)
	await get_tree().physics_frame
	# Act
	boss.call("_die", true)
	# Dans l'arène de test, ce boss est le dernier : sa mort gagne la partie et l'écran de fin fige le monde. On
	# regarde la chute seule, monde dégelé.
	# Compté en pas de physique (une machine chargée prend du retard sur l'horloge, pas sur la simulation).
	var steps := int(ceilf((float(rag["at_s"]) + SETTLE_S) * Engine.physics_ticks_per_second))
	for i in steps:
		get_tree().paused = false
		await get_tree().physics_frame
	# Assert : le pantin a pris le relais, le corps est couché sur le sol, ni dessous ni en l'air
	var sim := model.find_child(BossRagdoll.SIM_NAME, true, false) as PhysicalBoneSimulator3D
	assert_object(sim).override_failure_message("pas de pantin sous le squelette").is_not_null()
	assert_float(sim.influence).is_equal(1.0)
	var p := BossRagdoll.probe(sim)
	var floor_y := 0.0   # sol de l'arène de test
	assert_float(float(p["low"]) - floor_y).override_failure_message("point bas %.2f m" % float(p["low"])) \
			.is_between(-FLOOR_TOLERANCE, 0.5)
	assert_float(float(p["hips"]) - floor_y).override_failure_message("bassin %.2f m" % float(p["hips"])) \
			.is_less(LYING_HIPS_MAX)
	assert_bool(bool(p["still"])).override_failure_message("le corps bouge encore : %s" % str(sim.get_children().map(
			func(b: Node) -> String: return "%s %.2f" % [b.name, (b as PhysicalBone3D).linear_velocity.length()]))).is_true()
