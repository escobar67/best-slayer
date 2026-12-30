extends GdUnitTestSuite
## Pieds des héros en jeu (2026-12-30) : la jambe qui frappe part sans sursaut, l'arrêt de course se fait en vrais pas.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const PLAYER := "res://src/gameplay/player/player.tscn"

var _move := Vector2.ZERO


func _hero(id: String) -> CharacterBody3D:
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	var ground := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	shape.shape = WorldBoundaryShape3D.new()
	ground.add_child(shape)
	world.add_child(ground)
	var hero := (load(PLAYER) as PackedScene).instantiate() as CharacterBody3D
	hero.set("hero_id", id)
	world.add_child(hero)
	return hero


func _ticks(hero: CharacterBody3D, n: int, buttons := 0) -> void:
	for i in n:
		hero.call("submit_frame", InputFrame.make(0, _move, float(hero.get("pivot").rotation.y), buttons if i == 0 else 0))
		await get_tree().physics_frame


## Le nœud des pieds, trouvé par son script (son nom dépend de l'ordre de création).
func _feet(hero: CharacterBody3D) -> Node:
	for n in hero.find_children("*", "SkeletonModifier3D", true, false):
		if "kicking" in n:
			return n
	return null


func test_the_kicking_foot_is_not_jerked_up_by_the_drag_lift() -> void:
	_move = Vector2.ZERO
	var hero := _hero("demain_9")
	await _ticks(hero, 120)
	var feet := _feet(hero)
	assert_object(feet).is_not_null()
	if feet == null:
		return
	assert_int(int(feet.get("kicking"))).is_equal(-1)
	hero.get("pivot").rotation.y += 1.5   # le corps se tourne d'un coup vers la visée : c'est là que le pied sursautait
	await _ticks(hero, 1, InputFrame.ATTACK)
	var seen := false
	var highest := 0.0
	for i in 12:
		await _ticks(hero, 1)
		if int(feet.get("kicking")) == 1:
			seen = true
			highest = maxf(highest, float((feet.get("_st") as Array)[1].get("lift")))
	assert_bool(seen).override_failure_message("le coup n'a pas désigné sa jambe de frappe").is_true()
	assert_float(highest).is_less(0.04)
	await _ticks(hero, 120)
	assert_int(int(feet.get("kicking"))).is_equal(-1)


func test_the_run_stop_brakes_with_steps_then_plants_both_feet() -> void:
	var hero := _hero("fantassin")
	_move = Vector2.ZERO
	await _ticks(hero, 120)
	_move = Vector2(0, -1)
	await _ticks(hero, 70)
	var feet := _feet(hero)
	assert_object(feet).is_not_null()
	if feet == null:
		return
	assert_bool(bool(feet.get("braking"))).is_false()
	_move = Vector2.ZERO
	var braked := false
	for i in 90:
		await _ticks(hero, 1)
		braked = braked or bool(feet.get("braking"))
	assert_bool(braked).is_true()
	assert_bool(bool(feet.call("planted", 0)) and bool(feet.call("planted", 1))).is_true()
