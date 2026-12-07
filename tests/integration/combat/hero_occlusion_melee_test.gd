extends GdUnitTestSuite
## Occlusion caméra en mêlée (audit visuel du 2026-12-03, axe 5) dans la vraie arène, en solo : un ennemi entre la
## caméra et le héros devient translucide puis redevient opaque ; un ennemi derrière le héros reste opaque ; aides
## coupées = ancien comportement. Les collisions ne changent pas (couche et masque de l'ennemi relus).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const ENEMY := "res://src/gameplay/enemies/enemy.tscn"
const HeroOcclusion := preload("res://src/vfx/hero_occlusion.gd")

var fixture: RefCounted
var arena: Node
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


func _set_occlusion(on: bool) -> void:
	var fb := get_tree().root.get_node_or_null("Feedback")
	if _saved_cfg.is_empty():
		_saved_cfg = fb.get("cfg")
	var cfg := _saved_cfg.duplicate(true)
	((cfg["hero_readability"] as Dictionary)["occlusion"] as Dictionary)["enabled"] = on
	fb.set("cfg", cfg)


func _start() -> Node3D:
	fixture.call("begin", [{"slot": 1, "hero_id": "fantassin", "is_local": true, "bot": false}], "solo")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	var server := arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 1)
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	var hero := server.call("hero_in_slot", 1) as Node3D
	hero.set("hub_mode", true)
	(hero.get("camera") as Camera3D).make_current()
	for i in 10:
		await get_tree().process_frame
	return hero


## Ennemi immobile posé à `t` du chemin héros → caméra (0 = sur le héros, 1 = sur la caméra), au sol.
func _enemy_on_view_line(hero: Node3D, t: float) -> Node3D:
	var cam := hero.get("camera") as Camera3D
	var p := hero.global_position.lerp(cam.global_position, t)
	var e := (load(ENEMY) as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = Vector3(p.x, hero.global_position.y, p.z)
	e.set_physics_process(false)   # reste en place : on teste la vue, pas l'IA
	return e


func _occlusion(hero: Node3D) -> RefCounted:
	return hero.get_node("HeroReadability").get("occlusion")


func _mesh_transparency(e: Node3D) -> float:
	return HeroOcclusion.mesh_fade(((e.get_node("Body") as Node).find_children("*", "MeshInstance3D", true, false)
		.filter(func(m: Node) -> bool: return (m as MeshInstance3D).is_visible_in_tree())[0] as MeshInstance3D))


func test_enemy_between_camera_and_hero_turns_translucent_then_opaque_again() -> void:
	# Arrange
	var hero := await _start()
	var e := _enemy_on_view_line(hero, 0.45)
	var layer := (e as CollisionObject3D).collision_layer
	var mask := (e as CollisionObject3D).collision_mask
	# Act
	await get_tree().create_timer(0.6).timeout
	var faded := float(_occlusion(hero).call("enemy_transparency", e))
	var mesh_faded := _mesh_transparency(e)
	e.global_position = hero.global_position + (hero.global_position - (hero.get("camera") as Camera3D).global_position) \
		.normalized() * 4.0 * Vector3(1, 0, 1)
	await get_tree().create_timer(1.5).timeout
	# Assert
	assert_float(faded).is_greater(0.3)
	assert_float(mesh_faded).is_equal_approx(faded, 0.15)
	assert_float(float(_occlusion(hero).call("enemy_transparency", e))).is_equal(0.0)
	assert_float(_mesh_transparency(e)).is_equal(0.0)
	assert_int((e as CollisionObject3D).collision_layer).is_equal(layer)
	assert_int((e as CollisionObject3D).collision_mask).is_equal(mask)


func test_enemy_behind_the_hero_stays_opaque() -> void:
	# Arrange
	var hero := await _start()
	var e := _enemy_on_view_line(hero, -0.5)
	# Act
	await get_tree().create_timer(0.6).timeout
	# Assert
	assert_float(float(_occlusion(hero).call("enemy_transparency", e))).is_equal(0.0)
	assert_float(_mesh_transparency(e)).is_equal(0.0)


func test_occlusion_off_keeps_every_enemy_opaque() -> void:
	# Arrange
	_set_occlusion(false)
	var hero := await _start()
	var e := _enemy_on_view_line(hero, 0.45)
	# Act
	await get_tree().create_timer(0.6).timeout
	# Assert
	assert_float(_mesh_transparency(e)).is_equal(0.0)
	assert_float(float(_occlusion(hero).call("decor_strength"))).is_equal(0.0)


func test_decor_hole_opens_in_play() -> void:
	# Arrange
	var hero := await _start()
	# Act
	await get_tree().create_timer(0.6).timeout
	# Assert
	assert_float(float(_occlusion(hero).call("decor_strength"))).is_greater(0.9)
