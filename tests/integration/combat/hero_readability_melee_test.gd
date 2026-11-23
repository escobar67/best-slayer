extends GdUnitTestSuite
## Voir son héros dans la mêlée (chantier lisibilité du 2026-11-23) dans la vraie arène, en solo : le héros local est
## cerné et garde sa silhouette à travers les ennemis ; la caméra recule et monte quand des ennemis l'entourent, puis
## revient. Que la simulation n'est pas touchée est vérifié par le test d'or du solo (même partie, mêmes résultats).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const PlayerOutline := preload("res://src/core/player_outline.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const ENEMY := "res://src/gameplay/enemies/enemy.tscn"

var fixture: RefCounted
var arena: Node
var server: Node
var _saved_cfg := {}


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	if not _saved_cfg.is_empty():
		get_tree().root.get_node("Feedback").set("cfg", _saved_cfg)
		_saved_cfg = {}
	Rng.authority_override = -1
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


## Coupe ou rallume les aides pour ce test (les données chargées sont en lecture seule : copie posée sur l'autoload
## Feedback, rendue dans `after_test`).
func _set_enabled(on: bool) -> void:
	var fb := get_tree().root.get_node_or_null("Feedback")
	if _saved_cfg.is_empty():
		_saved_cfg = fb.get("cfg")
	var cfg := _saved_cfg.duplicate(true)
	(cfg["hero_readability"] as Dictionary)["enabled"] = on
	fb.set("cfg", cfg)


func _start() -> Node3D:
	fixture.call("begin", [{"slot": 1, "hero_id": "fantassin", "is_local": true, "bot": false}], "solo")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 1)
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	var hero := server.call("hero_in_slot", 1) as Node3D
	hero.set("hub_mode", true)   # invulnérable
	(hero.get("camera") as Camera3D).make_current()
	return hero


func _ring(hero: Node3D, count: int, radius: float) -> Array[Node3D]:
	var out: Array[Node3D] = []
	for i in count:
		var e := (load(ENEMY) as PackedScene).instantiate() as Node3D
		arena.add_child(e)
		e.global_position = hero.global_position + Vector3(radius, 0.3, 0).rotated(Vector3.UP, TAU * i / float(count))
		out.append(e)
	return out


func test_solo_hero_is_outlined_and_keeps_a_silhouette_behind_enemies() -> void:
	# Arrange
	var hero := await _start()
	# Act
	for i in 8:
		await get_tree().process_frame
	# Assert
	assert_object(hero.get_node_or_null("HeroReadability")).is_not_null()
	var mats: Array = hero.get("_model_mats")
	assert_bool(mats.is_empty()).is_false()
	for m: BaseMaterial3D in mats:
		assert_int(m.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_OUTLINE)
		assert_object(PlayerOutline.xray_pass(m)).is_not_null()


## Régression du 2026-11-23 (« on voit à travers l'épée ») : l'épée du Fantassin, posée après la stylisation du
## modèle, doit écrire le stencil du héros comme le reste du corps, sinon la silhouette dessine le bras par-dessus elle.
func test_sword_writes_the_hero_stencil_so_the_silhouette_never_shows_through_it() -> void:
	# Arrange
	var hero := await _start()
	# Act
	for i in 8:
		await get_tree().process_frame
	# Assert
	var sword := hero.get("_sword_mesh") as MeshInstance3D
	assert_object(sword).is_not_null()
	var mat := sword.get_surface_override_material(0) as BaseMaterial3D
	assert_bool((hero.get("_model_mats") as Array).has(mat)).is_true()
	assert_int(mat.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_OUTLINE)


func test_camera_pulls_back_when_surrounded_then_returns() -> void:
	# Arrange
	var hero := await _start()
	var arm := hero.get("spring_arm") as SpringArm3D
	var base := float((GameData.get_domain("hero_controller")["camera"] as Dictionary)["distance"])
	var pitch0 := arm.rotation.x
	for i in 10:
		await get_tree().process_frame
	var calm := arm.spring_length
	# Act : huit ennemis au contact (attentes en secondes : le lissage suit le temps, pas le nombre d'images)
	var ring := _ring(hero, 8, 1.4)
	await get_tree().create_timer(2.0).timeout
	var crowded := arm.spring_length
	var crowded_pitch := arm.rotation.x
	for e in ring:
		e.queue_free()
	await get_tree().create_timer(2.5).timeout
	# Assert : recul et caméra plus haute (tangage plus négatif), puis retour au moins à mi-chemin du réglage
	var cc: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["camera_crowd"]
	assert_float(calm).is_equal_approx(base, 0.05)
	assert_float(crowded).is_greater(base + float(cc["extra_distance"]) * 0.5)
	assert_float(crowded_pitch).is_less(pitch0 - deg_to_rad(float(cc["extra_pitch_deg"]) * 0.5))
	assert_float(arm.spring_length).is_less((crowded + base) * 0.5)


func test_aids_off_restore_the_old_camera() -> void:
	# Arrange : aides coupées (feedback.json > hero_readability.enabled = false)
	_set_enabled(false)
	var hero := await _start()
	var arm := hero.get("spring_arm") as SpringArm3D
	var base := float((GameData.get_domain("hero_controller")["camera"] as Dictionary)["distance"])
	# Act
	_ring(hero, 8, 1.4)
	for i in 60:
		await get_tree().process_frame
	# Assert
	assert_float(arm.spring_length).is_equal_approx(base, 0.05)
	for m: BaseMaterial3D in hero.get("_model_mats"):
		assert_object(PlayerOutline.xray_pass(m)).is_null()


func test_camera_assist_never_pushes_the_pitch_out_of_bounds_nor_drifts() -> void:
	# Arrange : aides coupées pour piloter l'aide de caméra à la main (relecture G1, B1)
	_set_enabled(false)
	var hero := await _start()
	var arm := hero.get("spring_arm") as SpringArm3D
	var lo := deg_to_rad(float(hero.get("pitch_min_deg")))
	var hi := deg_to_rad(float(hero.get("pitch_max_deg")))
	var assist := deg_to_rad(-10.0)
	# Act / Assert : joueur en butée basse, aide, poussée vers le bas, fin de l'aide
	hero.call("_rotate_camera", 0.0, -3.0)
	hero.call("set_camera_assist", 1.6, assist)
	assert_float(arm.rotation.x).is_greater_equal(lo - 0.0001)
	hero.call("_rotate_camera", 0.0, -1.0)
	hero.call("set_camera_assist", 0.0, 0.0)
	assert_float(arm.rotation.x).is_equal_approx(lo, 0.0001)
	# Joueur en butée haute, aide, poussée vers le haut, fin de l'aide : jamais au-delà de la butée
	hero.call("_rotate_camera", 0.0, 5.0)
	hero.call("set_camera_assist", 1.6, assist)
	assert_float(arm.rotation.x).is_equal_approx(hi + assist, 0.0001)
	hero.call("_rotate_camera", 0.0, 1.0)
	hero.call("set_camera_assist", 0.0, 0.0)
	assert_float(arm.rotation.x).is_equal_approx(hi, 0.0001)
	# Le recul s'ajoute à la distance réglée et s'annule
	var base := float((GameData.get_domain("hero_controller")["camera"] as Dictionary)["distance"])
	hero.call("set_camera_assist", 1.6, 0.0)
	assert_float(arm.spring_length).is_equal_approx(base + 1.6, 0.0001)
	hero.call("set_camera_assist", 0.0, 0.0)
	assert_float(arm.spring_length).is_equal_approx(base, 0.0001)


func test_turning_the_aids_off_mid_game_restores_the_old_look() -> void:
	# Arrange : mêlée avec aides actives
	var hero := await _start()
	_ring(hero, 8, 1.4)
	await get_tree().create_timer(1.5).timeout
	assert_float(float(hero.get("camera_extra_distance"))).is_greater(0.1)
	# Act : aides coupées
	_set_enabled(false)
	for i in 12:
		await get_tree().process_frame
	# Assert : caméra du joueur, plus de contour en solo, plus de silhouette
	assert_float(float(hero.get("camera_extra_distance"))).is_equal(0.0)
	assert_float(float(hero.get("camera_pitch_offset"))).is_equal(0.0)
	for m: BaseMaterial3D in hero.get("_model_mats"):
		assert_int(m.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_DISABLED)
		assert_object(PlayerOutline.xray_pass(m)).is_null()


func test_shoulder_view_recentres_in_melee_then_returns() -> void:
	# Arrange : au calme, le bras est décalé à droite (héros à gauche de l'écran)
	var hero := await _start()
	var arm := hero.get("spring_arm") as SpringArm3D
	var cam: Dictionary = GameData.get_domain("hero_controller")["camera"]
	var offset := float(cam["shoulder_offset"])
	await get_tree().create_timer(1.5).timeout
	var calm := arm.position.x
	# Act : encerclé, puis libéré
	var ring := _ring(hero, 8, 1.4)
	await get_tree().create_timer(2.0).timeout
	var crowded := arm.position.x
	for e in ring:
		e.queue_free()
	await get_tree().create_timer(4.0).timeout
	# Assert
	var cc: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["camera_crowd"]
	assert_float(calm).is_equal_approx(offset, 0.05)
	assert_float(crowded).is_less(offset * (1.0 - float(cc["shoulder_center"]) * 0.5))
	assert_float(arm.position.x).is_greater(offset * 0.8)


func test_shoulder_view_never_pushes_the_camera_into_a_wall_on_the_right() -> void:
	# Arrange : héros collé au mur le plus proche sur sa droite
	var hero := await _start()
	var pivot := hero.get("pivot") as Node3D
	var arm := hero.get("spring_arm") as SpringArm3D
	var right := pivot.global_basis.x
	var from := pivot.global_position
	var q := PhysicsRayQueryParameters3D.create(from, from + right * 80.0, arm.collision_mask, [(hero as CollisionObject3D).get_rid()])
	var hit := hero.get_world_3d().direct_space_state.intersect_ray(q)
	assert_bool(hit.is_empty()).override_failure_message("aucun mur à droite du héros dans l'arène").is_false()
	var wall: Vector3 = hit["position"]
	hero.global_position = Vector3(wall.x, hero.global_position.y, wall.z) - right * 0.5
	# Act
	await get_tree().create_timer(1.0).timeout
	# Assert : la caméra reste du côté du héros, avec la marge réglée devant le mur
	var cam: Dictionary = GameData.get_domain("hero_controller")["camera"]
	var free := pivot.global_position.distance_to(Vector3(wall.x, pivot.global_position.y, wall.z))
	assert_float(arm.position.x).is_less_equal(maxf(free - float(cam["shoulder_wall_margin"]), 0.0) + 0.02)
	assert_float(arm.position.x).is_less(float(cam["shoulder_offset"]))
