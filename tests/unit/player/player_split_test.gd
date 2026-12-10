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
