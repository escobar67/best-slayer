extends GdUnitTestSuite
## Saut non consommé utilisable en l'air (règle « à la Smash »), saut pendant / après un dash,
## attaque en dash, attaque sautée plongeante.

const F := preload("res://src/gameplay/player/input_frame.gd")
const PlayerScene := preload("res://src/gameplay/player/player.tscn")
const Dummy := preload("res://src/levels/hub/training_dummy.gd")

var root: Node3D
var p: CharacterBody3D


func _box(size: Vector3, pos: Vector3) -> void:
	var b := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var sh := BoxShape3D.new()
	sh.size = size
	cs.shape = sh
	b.add_child(cs)
	b.position = pos
	root.add_child(b)


func before_test() -> void:
	root = Node3D.new()
	add_child(root)
	_box(Vector3(3, 1, 3), Vector3(0, -0.5, 0))          # plateforme
	_box(Vector3(80, 1, 80), Vector3(0, -20.5, 0))       # sol très bas
	p = PlayerScene.instantiate()
	p.set("is_local", false)
	p.set("dash_cooldown", 0.0)
	root.add_child(p)
	for i in 4:
		await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(root):
		root.queue_free()
	await get_tree().process_frame


func _ticks(n: int, move := Vector2.ZERO) -> void:
	for i in n:
		p.submit_frame(F.make(0, move, 0.0, 0))
		await get_tree().physics_frame


func _press(button: int, move := Vector2.ZERO) -> void:
	p.submit_frame(F.make(0, move, 0.0, button))
	await get_tree().physics_frame


func test_unused_jump_is_kept_after_walking_off_a_ledge() -> void:
	var jumps := [0]
	p.jumped.connect(func() -> void: jumps[0] += 1)
	for i in 60:   # on sort de la plateforme en marchant, puis on tombe bien après le coyote time
		await _ticks(1, Vector2(0, -1))
		if p.global_position.y < -1.0:
			break
	assert_bool(p.is_on_floor()).is_false()
	await _press(F.JUMP)
	assert_int(jumps[0]).is_equal(1)
	assert_float(p.velocity.y).is_greater(0.0)
	await _ticks(3)
	await _press(F.JUMP)   # pas de deuxième saut
	assert_int(jumps[0]).is_equal(1)


func test_dash_off_ledge_then_jump_and_jump_cancels_dash() -> void:
	var jumps := [0]
	p.jumped.connect(func() -> void: jumps[0] += 1)
	await _press(F.DASH, Vector2(0, -1))
	await _ticks(4, Vector2(0, -1))
	assert_bool(p.get("is_dashing")).is_true()
	await _press(F.JUMP, Vector2(0, -1))   # saut pendant le dash
	assert_bool(p.get("is_dashing")).is_false()
	assert_int(jumps[0]).is_equal(1)


func test_dash_attack_hits_once() -> void:
	var d: Node = Dummy.new()
	d.position = Vector3(0, 0, -3.2)
	_box(Vector3(3, 1, 6), Vector3(0, -0.5, -3))
	root.add_child(d)
	await get_tree().physics_frame
	await _press(F.DASH, Vector2(0, -1))
	await _ticks(2, Vector2(0, -1))
	await _press(F.ATTACK, Vector2(0, -1))
	assert_str(str(p.get("_special_kind"))).is_equal("dash")
	assert_bool(p.is_invulnerable()).is_true()   # la percée est invulnérable
	await _ticks(20)
	assert_int(int(d.get("_last"))).is_in([20, 40])   # touché une seule fois (crit possible)
	assert_float(p.global_position.z).is_less(-3.2)   # la percée traverse la cible au lieu de s'arrêter devant
	assert_bool(p.get("is_attacking")).is_false()     # récupération terminée


func test_recall_charge_can_be_spent_on_dash_attack() -> void:
	var dummy: Node = Dummy.new()
	dummy.position = Vector3(0, 0, -3.2)
	_box(Vector3(3, 1, 6), Vector3(0, -0.5, -3))
	root.add_child(dummy)
	await get_tree().physics_frame
	p.set("_return_cut_ticks", 18)
	await _press(F.DASH, Vector2(0, -1))
	await _ticks(2, Vector2(0, -1))
	await _press(F.ATTACK, Vector2(0, -1))
	assert_int(p.get("_return_cut_ticks")).is_equal(0)
	assert_bool(p.get("_return_cut")).is_true()
	await _ticks(20)
	assert_int(int(dummy.get("_last"))).is_in([26, 52])
	assert_bool(p.get("_return_cut")).is_false()


func test_plunge_attack_hits_area_on_landing() -> void:
	var d: Node = Dummy.new()
	d.position = Vector3(1.4, 0, 0)
	root.add_child(d)
	var landed := [-1]
	p.plunge_landed.connect(func(h: int) -> void: landed[0] = h)
	await _press(F.JUMP)
	await _ticks(10)
	await _press(F.ATTACK)
	assert_bool(p.get("_plunging")).is_true()
	await _ticks(30)
	assert_int(landed[0]).is_greater_equal(1)
	assert_int(int(d.get("_last"))).is_equal(20)


## Retour de test 2026-11-10 : la capsule glissait du bord des plateformes alors que les pieds étaient dessus.
## Collision à fond plat : le héros tient debout tant que son centre est à moins d'un rayon du bord.
func test_stands_on_platform_edge() -> void:
	_box(Vector3(2, 2, 2), Vector3(4, 1, 0))      # plateforme : bord à x = 5
	p.global_position = Vector3(5.3, 2.3, 0)       # 0,3 m dans le vide
	p.velocity = Vector3.ZERO
	await _ticks(60)
	assert_bool(p.is_on_floor()).is_true()
	assert_float(p.global_position.y).is_greater(1.9)
