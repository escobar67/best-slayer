extends GdUnitTestSuite
## Découpe de `player.gd` (audit AAA 2026-12-09, constat 24) : caméra (`hero_camera.gd`), présentation des coups
## (`hero_hit_present.gd`) et prédiction réseau (`hero_prediction.gd`) sont des nœuds enfants du héros. Les relais
## gardés dans `player.gd` (lus par d'autres fichiers, des tests et des outils) doivent lire et écrire le même état.
## Héros créé sans scène ni arbre : les relais marchent avant `_ready` et rien ne fuit à sa libération.

const PlayerScript := preload("res://src/gameplay/player/player.gd")
const HeroCamera := preload("res://src/gameplay/player/hero_camera.gd")
const HeroHitPresent := preload("res://src/gameplay/player/hero_hit_present.gd")
const HeroPrediction := preload("res://src/gameplay/player/hero_prediction.gd")

var _hero: CharacterBody3D


func before_test() -> void:
	_hero = PlayerScript.new()


func after_test() -> void:
	if is_instance_valid(_hero):
		_hero.free()


func test_hero_owns_one_node_per_extracted_part() -> void:
	var cam: Node = _hero.get("_cam_rig")
	var fx: Node = _hero.get("_hit_fx")
	var pred: Node = _hero.get("_net_pred")
	assert_object(cam.get_script()).is_same(HeroCamera)
	assert_object(fx.get_script()).is_same(HeroHitPresent)
	assert_object(pred.get_script()).is_same(HeroPrediction)
	assert_str(String(cam.name)).is_equal("HeroCamera")
	assert_str(String(fx.name)).is_equal("HeroHitPresent")
	assert_str(String(pred.name)).is_equal("HeroPrediction")


func test_camera_relays_read_and_write_the_camera_node() -> void:
	var cam: Node = _hero.get("_cam_rig")
	_hero.set("camera_extra_distance", 1.6)
	_hero.set("camera_pitch_offset", -0.2)
	_hero.set("camera_shoulder_scale", 0.25)
	_hero.set("_base_fov", 80.0)
	assert_float(float(cam.get("extra_distance"))).is_equal(1.6)
	assert_float(float(cam.get("pitch_offset"))).is_equal(-0.2)
	assert_float(float(cam.get("shoulder_scale"))).is_equal(0.25)
	assert_float(float(cam.get("base_fov"))).is_equal(80.0)
	# Secousse : `add_shake` passe par la caméra, plafonnée à 1, et `_shake` (lu par Feedback) la rend
	_hero.call("add_shake", 0.7)
	_hero.call("add_shake", 0.7)
	assert_float(float(_hero.get("_shake"))).is_equal(1.0)
	assert_float(float(cam.get("shake"))).is_equal(1.0)


func test_shoulder_target_relay_matches_the_camera_function() -> void:
	for args: Array in [[0.75, 1.0, INF, 0.3], [0.75, 1.0, 0.6, 0.3], [0.75, 0.5, INF, 0.3], [0.0, 1.0, INF, 0.3]]:
		assert_float(PlayerScript.shoulder_target(args[0], args[1], args[2], args[3])) \
			.is_equal(HeroCamera.shoulder_target(args[0], args[1], args[2], args[3]))


func test_prediction_relays_read_and_write_the_prediction_node() -> void:
	var pred: Node = _hero.get("_net_pred")
	_hero.set("_tick_budget", -5.0)
	assert_float(float(pred.get("tick_budget"))).is_equal(-5.0)
	# Hors réplique : pas de prédiction, aucun accusé gardé
	_hero.call("enable_prediction", {})
	assert_bool(bool(_hero.get("predicted"))).is_false()
	_hero.call("queue_net_ack", {"tick": 1})
	assert_int((pred.get("acks") as Array).size()).is_equal(0)


func test_sword_relays_are_empty_before_the_model_is_fitted() -> void:
	assert_object(_hero.get("_sword_mesh")).is_null()
	assert_object(_hero.get("_sword_extension")).is_null()
	assert_that(PlayerScript.SWORD_ENERGY).is_equal(HeroHitPresent.SWORD_ENERGY)


# --- Partie 2 (audit AAA 2026-12-09, constat 24) : modules sans nœud (RefCounted) ----------------------------------

const HeroUltimate := preload("res://src/gameplay/player/hero_ultimate.gd")
const HeroEmprise := preload("res://src/gameplay/player/hero_emprise.gd")
const HeroSkill := preload("res://src/gameplay/player/hero_skill.gd")
const HeroHurt := preload("res://src/gameplay/player/hero_hurt.gd")
const HeroItems := preload("res://src/gameplay/player/hero_items.gd")
const HeroSheet := preload("res://src/gameplay/player/hero_sheet.gd")
const GameData := preload("res://src/core/game_data.gd")


## Héros prêt pour les relais qui lisent les stats, sans arbre ni scène : fiche chargée, bloc de stats construit.
func _hero_with_stats() -> CharacterBody3D:
	_hero.call("load_controller_settings")
	_hero.call("_load_hero")
	_hero.call("_build_stat_block")
	_hero.set("health", float(_hero.get("max_health")))
	return _hero


func test_hero_owns_one_module_per_part_two_piece() -> void:
	var parts := {"_ult_part": HeroUltimate, "_rust_part": HeroEmprise, "_skill_part": HeroSkill,
		"_hurt_part": HeroHurt, "_items_part": HeroItems, "_sheet_part": HeroSheet}
	for member: String in parts:
		var part: Object = _hero.get(member)
		assert_object(part).is_not_null()
		assert_object(part.get_script()).is_same(parts[member])
		# Pas de nœud : l'arbre du héros ne change pas
		assert_bool(part is RefCounted).is_true()
		assert_object(part.get("_h")).is_same(_hero)


func test_sheet_relays_write_the_hero_settings() -> void:
	_hero.call("load_controller_settings")
	var ds: Dictionary = GameData.get_domain("hero_controller").get("dash", {})
	assert_float(float(_hero.get("dash_fov_kick"))).is_equal(float(ds.get("fov_kick_deg", 12.0)))
	_hero.call("_load_hero")
	var sheet: Dictionary = GameData.get_domain("hero_fantassin")
	assert_float(float(_hero.get("max_health"))).is_equal(float(sheet.get("stats", {}).get("max_health", 100.0)))
	assert_float(float(_hero.get("skill_cooldown"))).is_equal(float(sheet.get("skill", {}).get("cooldown", 4.0)))
	# Touches de secours sans Settings : les actions du héros existent
	_hero.call("_setup_input_map")
	for action: String in ["move_forward", "dash", "attack", "skill", "ultimate"]:
		assert_bool(InputMap.has_action(action)).is_true()


func test_hurt_relays_read_the_hero_state() -> void:
	var hero := _hero_with_stats()
	var profile: Dictionary = hero.call("combat_profile")
	assert_str(str(profile.get("team"))).is_equal("hero")
	assert_bool(bool(profile.get("dead"))).is_false()
	assert_float(float(profile.get("armor"))).is_equal(float(hero.call("stat", "armor")))
	hero.set("hub_mode", true)
	assert_bool(bool((hero.call("combat_profile") as Dictionary).get("invulnerable"))).is_true()
	# Riposte du Second souffle : soin plafonné aux PV manquants
	hero.set("health", float(hero.get("max_health")) - 3.0)
	hero.call("_riposte_heal", 1000.0)
	assert_float(float(hero.get("health"))).is_equal(float(hero.get("max_health")))


func test_skill_relays_read_the_hero_state() -> void:
	var hero := _hero_with_stats()
	assert_bool(bool(hero.call("_has_boomerang_out"))).is_false()
	assert_float(float(hero.call("get_skill_cooldown_ratio"))).is_equal(0.0)
	hero.set("_skill_cooldown_left", float(hero.call("_skill_cooldown_total")) * 0.5)
	assert_float(float(hero.call("get_skill_cooldown_ratio"))).is_equal_approx(0.5, 0.02)
	# Sans lame en vol : le nom de la compétence (fiche du héros)
	var sk: Dictionary = GameData.get_domain("hero_fantassin").get("skill", {})
	assert_str(str(hero.call("skill_prompt"))).is_equal(str(sk.get("name", "Lame")))
	# Garde d'entraînement de Brèche : seulement au hub
	assert_bool(bool(hero.call("practice_guard_impact"))).is_false()


func test_items_relay_counts_the_item_and_its_special() -> void:
	var hero := _hero_with_stats()
	var seen: Array = []
	hero.connect("item_added", func(item: Dictionary) -> void: seen.append(item))
	hero.set("_replaying_items", true)   # sans éclat ni son : le héros n'est pas dans l'arbre
	hero.call("add_item", {"id": "essai", "special": "hourglass", "stats": {}})
	assert_int(int((hero.get("inventory") as Dictionary).get("essai", 0))).is_equal(1)
	assert_int(int(hero.call("special_count", "hourglass"))).is_equal(1)
	assert_int((hero.get("picked_items") as Array).size()).is_equal(1)
	assert_int(seen.size()).is_equal(1)


func test_emprise_and_ultimate_relays_without_marks() -> void:
	var hero := _hero_with_stats()
	var enemy: Node3D = auto_free(Node3D.new())
	assert_int(int(hero.call("rust_marks_on", enemy))).is_equal(0)
	assert_float(float(hero.call("rust_rip", enemy, true))).is_equal(0.0)
	assert_object(hero.call("_rust_label", enemy, false)).is_null()
	# Pas un ennemi : aucune marque posée
	hero.call("_add_rust", enemy)
	assert_int(enemy.get_child_count()).is_equal(0)
	# Jauge vide : l'ultime est refusé, aucune préparation ne démarre
	hero.call("_use_ultimate")
	assert_float(float(hero.get("_ult_windup_left"))).is_equal(-1.0)
	assert_float(float(hero.call("get_ultimate_ratio"))).is_equal(0.0)


# --- Partie 3 (audit AAA 2026-12-09, constat 24) : attaque de base, attaque sautée, ruées et dash -------------------

const HeroAttack := preload("res://src/gameplay/player/hero_attack.gd")
const HeroPlunge := preload("res://src/gameplay/player/hero_plunge.gd")
const HeroRush := preload("res://src/gameplay/player/hero_rush.gd")


func test_hero_owns_one_module_per_part_three_piece() -> void:
	var parts := {"_attack_part": HeroAttack, "_plunge_part": HeroPlunge, "_rush_part": HeroRush}
	for member: String in parts:
		var part: Object = _hero.get(member)
		assert_object(part).is_not_null()
		assert_object(part.get_script()).is_same(parts[member])
		assert_bool(part is RefCounted).is_true()
		assert_object(part.get("_h")).is_same(_hero)


func test_attack_relays_read_and_write_the_hero_state() -> void:
	var hero := _hero_with_stats()
	var n: int = (hero.get("combo_damage") as Array).size()
	# Finisher : dernier coup du combo, hors coup spécial
	hero.set("_combo_step", n - 1)
	assert_bool(bool(hero.call("_is_finisher"))).is_true()
	hero.set("_special_kind", "dash")
	assert_bool(bool(hero.call("_is_finisher"))).is_false()
	# Coupe de retour : armée par la recharge de coupe, bonus de la fiche, puis désarmée à l'annulation
	hero.set("_return_cut_ticks", 5)
	hero.call("_consume_return_cut")
	assert_bool(bool(hero.get("_return_cut"))).is_true()
	assert_int(int(hero.get("_return_cut_ticks"))).is_equal(0)
	assert_float(float(hero.call("_return_cut_bonus"))).is_greater(0.0)
	hero.set("is_attacking", true)
	hero.call("_cancel_attack")
	assert_bool(bool(hero.get("is_attacking"))).is_false()
	assert_bool(bool(hero.get("_return_cut"))).is_false()
	assert_str(str(hero.get("_special_kind"))).is_empty()
	# Curseur de visée : lecture seule, premier coup du combo hors combo en cours
	var preview: Dictionary = hero.call("aim_preview")
	assert_int(int(preview.get("step"))).is_equal(0)
	assert_float(float(preview.get("reach"))).is_equal(float(hero.call("melee_reach")))


func test_lunge_relay_starts_a_rush_on_the_hero() -> void:
	var hero := _hero_with_stats()
	hero.set("body", auto_free(Node3D.new()))   # `@onready var body` : pas de scène ici
	var cfg := {"damage": 1.0, "knockback": 0.0, "strike_ticks": 7, "tag": "dash_attack"}
	hero.call("start_lunge", Vector3.LEFT, cfg, "charge")
	assert_bool(bool(hero.get("is_attacking"))).is_true()
	assert_str(str(hero.get("_special_kind"))).is_equal("charge")
	assert_int(int(hero.get("_strike_ticks_left"))).is_equal(7)
	assert_that(hero.get("_attack_dir")).is_equal(Vector3.LEFT)
	assert_int(int(hero.get("_combo_step"))).is_equal(-1)


# --- Partie 4 (audit AAA 2026-12-09, constat 24) : montage, kills et XP, cycle de vie, pas de simulation -------------

const HeroSetup := preload("res://src/gameplay/player/hero_setup.gd")
const HeroProgress := preload("res://src/gameplay/player/hero_progress.gd")
const HeroLife := preload("res://src/gameplay/player/hero_life.gd")
const HeroTick := preload("res://src/gameplay/player/hero_tick.gd")


func test_hero_owns_one_module_per_part_four_piece() -> void:
	var parts := {"_setup_part": HeroSetup, "_progress_part": HeroProgress, "_life_part": HeroLife, "_tick_part": HeroTick}
	for member: String in parts:
		var part: Object = _hero.get(member)
		assert_object(part).is_not_null()
		assert_object(part.get_script()).is_same(parts[member])
		assert_bool(part is RefCounted).is_true()
		assert_object(part.get("_h")).is_same(_hero)


func test_progress_relays_gain_xp_and_react_to_kills() -> void:
	var hero := _hero_with_stats()
	var seen: Array = []
	hero.connect("xp_changed", func(xp: int, _needed: int, _level: int) -> void: seen.append(xp))
	hero.set("_dead", true)
	hero.call("add_xp", 1)   # à terre : rien
	assert_int(seen.size()).is_equal(0)
	hero.set("_dead", false)
	hero.call("add_xp", 1)
	assert_int(seen.size()).is_equal(1)
	# Réplique : un kill ne déclenche rien ici (l'hôte décide)
	hero.set("replica", true)
	var before := float(hero.get("ult_charge"))
	hero.call("_on_combat_killed", auto_free(Node3D.new()), hero)
	assert_float(float(hero.get("ult_charge"))).is_equal(before)


func test_life_relays_show_the_host_state_on_a_replica_only() -> void:
	var hero := _hero_with_stats()
	var hp := float(hero.get("health"))
	hero.call("apply_replica_state", 1.0, 2.0, false)   # hors réplique : sans effet
	assert_float(float(hero.get("health"))).is_equal(hp)
	hero.set("replica", true)
	hero.call("apply_replica_state", 1.0, 2.0, false)
	assert_float(float(hero.get("health"))).is_equal(1.0)
	assert_float(float(hero.get("max_health"))).is_equal(2.0)
	# Sans bloc d'arrivée joué (pas de HeroEntrance hors arbre) : aucun verrou
	hero.call("begin_entrance")
	assert_int(int(hero.call("entrance_lock_ticks"))).is_equal(0)


func test_dash_minimum_cooldown_relay_matches_the_rush_module() -> void:
	var hero := _hero_with_stats()
	assert_float(float(hero.call("dash_cooldown_min"))).is_equal(float((hero.get("_rush_part") as Object).call("cooldown_min")))
	assert_float(float(hero.call("dash_cooldown_min"))).is_greater(0.0)
