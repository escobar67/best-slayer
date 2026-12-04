extends GdUnitTestSuite
## Couvre : GDD Combat & dégâts, cas limite « Zone d'effet à travers un mur » — avec la vraie physique :
## un mur, un fût ou un socle entre le centre d'une explosion et la cible la protège ; un combattant ne protège pas.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")


class Fighter extends CharacterBody3D:
	var team := "hero"
	var received := 0

	func combat_profile() -> Dictionary:
		return {"armor": 0.0, "resist": {}, "invulnerable": false, "dead": false, "team": team}

	func on_damage(final: int, _packet: RefCounted) -> void:
		received += final


func _fighter(pos: Vector3, layer := HitQuery.LAYER_HERO) -> Fighter:
	var f := Fighter.new()
	f.collision_layer = layer
	var shape := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = 0.4
	cap.height = 1.8
	shape.shape = cap
	shape.position.y = 0.9
	f.add_child(shape)
	add_child(auto_free(f))
	f.global_position = pos
	return f


## Bloc de décor (calque 1) : `size` en mètres, posé au sol à `pos`.
func _block(pos: Vector3, size: Vector3) -> StaticBody3D:
	var b := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = size
	shape.shape = box
	shape.position.y = size.y * 0.5
	b.add_child(shape)
	add_child(auto_free(b))
	b.global_position = pos
	return b


func _settle() -> void:
	await get_tree().physics_frame
	await get_tree().physics_frame


func _blast(target: Node, at: Vector3, opts := {}) -> int:
	var o := {"area": true, "team": "enemy", "tag": "blast"}
	o.merge(opts, true)
	return Combat.hit(target, 30.0, at, 8.0, o)


func test_open_ground_explosion_hits() -> void:
	var hero := _fighter(Vector3(0, 0, -2.5))
	await _settle()
	assert_int(_blast(hero, Vector3.ZERO)).is_equal(30)


func test_pillar_between_center_and_hero_protects_him() -> void:
	var hero := _fighter(Vector3(0, 0, -2.5))
	_block(Vector3(0, 0, -1.2), Vector3(1.0, 3.0, 0.6))
	await _settle()
	assert_int(_blast(hero, Vector3.ZERO)).is_equal(0)
	assert_int(hero.received).is_equal(0)


func test_crouching_behind_a_low_plinth_covers_from_a_ground_blast() -> void:
	# Socle de l'arène (0,9 m) collé au héros, explosion au sol de l'autre côté
	var hero := _fighter(Vector3(0, 0, -2.8))
	_block(Vector3(0, 0, -1.8), Vector3(3.4, 0.9, 1.0))
	await _settle()
	assert_int(_blast(hero, Vector3(0, 0, -0.4))).is_equal(0)


func test_a_cover_to_the_side_does_not_protect() -> void:
	var hero := _fighter(Vector3(0, 0, -2.5))
	_block(Vector3(2.0, 0, -1.2), Vector3(1.0, 3.0, 0.6))
	await _settle()
	assert_int(_blast(hero, Vector3.ZERO)).is_equal(30)


func test_another_fighter_is_not_cover() -> void:
	var hero := _fighter(Vector3(0, 0, -3.0))
	_fighter(Vector3(0, 0, -1.5), HitQuery.LAYER_ENEMY | 1)  # même sur le calque du décor
	await _settle()
	assert_int(_blast(hero, Vector3.ZERO)).is_equal(30)


func test_cover_works_both_ways_for_hero_area_attacks() -> void:
	var enemy := _fighter(Vector3(0, 0, -2.5), HitQuery.LAYER_ENEMY)
	enemy.team = "enemy"
	_block(Vector3(0, 0, -1.2), Vector3(1.0, 3.0, 0.6))
	await _settle()
	assert_int(Combat.hit(enemy, 30.0, Vector3.ZERO, 8.0, {"area": true, "team": "hero", "tag": "plunge"})).is_equal(0)


func test_direct_hits_soft_zones_and_exact_boss_zones_ignore_cover() -> void:
	var hero := _fighter(Vector3(0, 0, -2.5))
	_block(Vector3(0, 0, -1.2), Vector3(1.0, 3.0, 0.6))
	await _settle()
	assert_int(Combat.hit(hero, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_equal(10)
	assert_int(_blast(hero, Vector3.ZERO, {"soft": true})).is_equal(30)
	assert_int(_blast(hero, Vector3.ZERO, {"tag": "pendulum"})).is_equal(30)
