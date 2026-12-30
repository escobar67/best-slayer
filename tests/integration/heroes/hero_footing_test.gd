extends GdUnitTestSuite
## Pieds plantés, enchaînement par élan et bruit des pas sur un vrai héros (2026-12-30).

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var _world: Node3D


func before_test() -> void:
	_world = auto_free(Node3D.new())
	add_child(_world)
	var body := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	shape.shape = WorldBoundaryShape3D.new()
	body.add_child(shape)
	_world.add_child(body)


func _spawn(id: String) -> CharacterBody3D:
	var hero := (load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate() as CharacterBody3D
	hero.set("hero_id", id)
	_world.add_child(hero)
	return hero


func _hold(hero: CharacterBody3D, frames: int, move := Vector2.ZERO, buttons := 0) -> void:
	for f in frames:
		hero.call("submit_frame", InputFrame.make(0, move, float(hero.get("pivot").rotation.y), buttons if f == 0 else 0))
		await get_tree().physics_frame


func _heard(hero: CharacterBody3D) -> Array[String]:
	var out: Array[String] = []
	hero.get_node("HeroFootsteps").connect("played", func(ev: String, _db: float) -> void: out.append(ev))
	return out


func test_running_is_heard_step_by_step() -> void:
	for id: String in ["fantassin", "breche", "demain_9"]:
		var hero := _spawn(id)
		await _hold(hero, 150)
		var heard := _heard(hero)
		await _hold(hero, 90, Vector2(0, -1))
		assert_int(heard.size()).override_failure_message("%s : %s" % [id, heard]).is_between(3, 12)
		for ev in heard:
			assert_str(ev).is_equal("pas_%s_pierre" % id)
			assert_bool((Audio.cfg["events"] as Dictionary).has(ev)).is_true()
		hero.queue_free()
		await get_tree().process_frame


func test_severe_levitates_without_steps() -> void:
	var hero := _spawn("severe")
	await _hold(hero, 60)
	assert_object(hero.get_node_or_null("HeroFootsteps")).is_null()


func test_steel_under_the_foot_sounds_like_metal() -> void:
	var hero := _spawn("fantassin")
	await _hold(hero, 30)
	var slab := StaticBody3D.new()
	slab.set_meta(&"surface", "metal")
	var cs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(4, 0.2, 4)
	cs.shape = box
	slab.add_child(cs)
	_world.add_child(slab)
	slab.position = Vector3(20, 0.1, 0)
	await _hold(hero, 3)
	var steps := hero.get_node("HeroFootsteps")
	assert_str(str(steps.call("surface_at", Vector3(20, 0.2, 0)))).is_equal("metal")
	assert_str(str(steps.call("surface_at", Vector3(10, 0, 0)))).is_equal("pierre")


## Au repos après une course, les deux pieds sont posés et ne bougent plus.
func test_feet_stay_still_once_stopped() -> void:
	var hero := _spawn("fantassin")
	await _hold(hero, 120)
	await _hold(hero, 60, Vector2(0, -1))
	await _hold(hero, 90)
	var feet := hero.get_node("Body/Model").find_child("HeroFeet", true, false)
	var before: Array[Vector3] = [feet.call("foot_position", 0), feet.call("foot_position", 1)]
	await _hold(hero, 20)
	for side in 2:
		var d: Vector3 = (feet.call("foot_position", side) as Vector3) - before[side]
		assert_float(Vector2(d.x, d.z).length()).is_less(0.03)


## Le premier geste part de la pose affichée : l'écart existe à la coupe puis s'éteint.
func test_attack_starts_from_the_displayed_pose_then_settles() -> void:
	var hero := _spawn("fantassin")
	await _hold(hero, 150)
	var inertia := hero.get_node("Body/Model").find_child("HeroInertia", true, false)
	assert_float(float(inertia.call("residual"))).is_less(0.02)
	var anim := hero.get_node("HeroAnimator").call("anim_player") as AnimationPlayer
	await _hold(hero, 2, Vector2.ZERO, InputFrame.ATTACK)
	var clip := anim.current_animation
	var start := float(inertia.call("residual"))
	assert_float(start).is_greater(0.3)
	var last := start
	while anim.current_animation == clip:   # jusqu'à la fin du même coup
		last = float(inertia.call("residual"))
		await _hold(hero, 1)
	assert_float(last).is_less(start * 0.35)
