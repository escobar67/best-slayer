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


## Pendant un combo sur place, les pieds qui se lèvent puis se reposent s'entendent aussi.
func test_steps_of_a_combo_are_heard() -> void:
	for id: String in ["fantassin", "demain_9"]:
		var hero := _spawn(id)
		await _hold(hero, 150)
		var heard := _heard(hero)
		for i in 20:
			await _hold(hero, 6, Vector2.ZERO, InputFrame.ATTACK)
		assert_int(heard.size()).override_failure_message("%s : %d" % [id, heard.size()]).is_between(3, 11)
		hero.queue_free()
		await get_tree().process_frame


## Un débris sous un seul pied : ce pied monte dessus, l'autre reste sur la dalle.
func test_each_foot_rests_on_its_own_ground() -> void:
	var hero := _spawn("fantassin")
	await _hold(hero, 120)
	var feet := hero.get_node("Body/Model").find_child("HeroFeet", true, false)
	var left: Vector3 = feet.call("foot_position", 0)
	var right: Vector3 = feet.call("foot_position", 1)
	var slab := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(0.3, 0.1, 0.6)
	cs.shape = box
	slab.add_child(cs)
	slab.collision_mask = 0
	_world.add_child(slab)
	var out := (left - right).normalized()
	slab.global_position = Vector3(left.x, 0.05, left.z) + Vector3(out.x, 0.0, out.z) * 0.1
	hero.set_physics_process(false)   # le corps ne bouge pas : seule la pose répond
	for i in 30:
		await get_tree().process_frame
	assert_float((feet.call("foot_position", 0) as Vector3).y - left.y).is_between(0.05, 0.13)
	assert_float(absf((feet.call("foot_position", 1) as Vector3).y - right.y)).is_less(0.04)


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


## Point le plus bas des pieds affichés (m, 0 = semelle au contact) et glissement moyen des pieds au ras du sol (m/s)
## pendant `frames` images de `move` et de coups répétés.
func _footing(hero: CharacterBody3D, frames: int, move: Vector2, attack: bool) -> Dictionary:
	var sk := hero.get_node("Body/Model").find_child("Skeleton3D", true, false) as Skeleton3D
	var seen := {"low": INF, "slip": 0.0, "n": 0, "prev": [], "shown": 0, "floating": 0}
	var watch := func() -> void:
		if Engine.is_in_physics_frame():
			return   # pose du clip, pas encore corrigée ni affichée
		var now: Array = []
		var sole := INF
		# Le corps avance par ticks : son retard sur l'écran est commun à tout le héros, ce n'est pas un glissement
		var ahead := hero.velocity * Engine.get_physics_interpolation_fraction() / Engine.physics_ticks_per_second
		ahead.y = 0.0
		for side: String in ["Left", "Right"]:
			for bone: String in ["Foot", "ToeBase"]:
				var b := sk.find_bone("mixamorig_" + side + bone)
				var at := sk.global_transform * sk.get_bone_global_pose(b).origin
				var h := at.y - (sk.global_transform * sk.get_bone_global_rest(b).origin).y
				seen["low"] = minf(seen["low"], h)
				sole = minf(sole, h)
				if bone == "ToeBase":
					now.append([at + ahead, h, at - hero.global_position])
		seen["shown"] += 1
		seen["floating"] += int(sole > 0.05)
		var prev: Array = seen["prev"]
		for i in prev.size():
			var forward: bool = (now[i][2] - prev[i][2]).dot(hero.velocity) > 0.0 and hero.velocity.length() > 2.0
			if now[i][1] < 0.03 and prev[i][1] < 0.03 and not forward:
				var d: Vector3 = now[i][0] - prev[i][0]
				seen["slip"] += Vector2(d.x, d.z).length() / maxf(get_process_delta_time(), 0.001)
				seen["n"] += 1
		seen["prev"] = now
	sk.skeleton_updated.connect(watch)
	for f in frames:
		await _hold(hero, 1, move, InputFrame.ATTACK if attack and f % 6 == 0 else 0)
	sk.skeleton_updated.disconnect(watch)
	return {"low": seen["low"], "slip": seen["slip"] / maxf(seen["n"], 1.0),
		"floating": float(seen["floating"]) / maxf(seen["shown"], 1.0)}


## Les clips du combo descendent la botte du Fantassin jusqu'à 23 cm sous la dalle : elle doit rester dessus.
func test_feet_never_sink_into_the_floor_during_a_combo() -> void:
	for id: String in ["fantassin", "breche", "demain_9"]:
		var hero := _spawn(id)
		await _hold(hero, 150)
		var seen := await _footing(hero, 90, Vector2.ZERO, true)
		assert_float(seen["low"]).override_failure_message("%s : %.3f m" % [id, seen["low"]]).is_greater(-0.04)
		hero.queue_free()
		await get_tree().process_frame


func test_feet_do_not_slide_while_running() -> void:
	for id: String in ["fantassin", "breche", "demain_9"]:
		var hero := _spawn(id)
		await _hold(hero, 150)
		await _hold(hero, 30, Vector2(0, -1))
		var seen := await _footing(hero, 60, Vector2(0, -1), false)
		assert_float(seen["slip"]).override_failure_message("%s : %.2f m/s" % [id, seen["slip"]]).is_less(0.9)
		# Une course a des envols, mais le héros touche le sol plus de la moitié du temps
		assert_float(seen["floating"]).override_failure_message("%s en l'air %.2f" % [id, seen["floating"]]).is_less(0.5)
		hero.queue_free()
		await get_tree().process_frame


## L'enchaînement par élan ne doit pas mettre le bras en retard : au premier tick actif, la pose est celle du coup.
func test_the_pose_is_in_place_when_the_hit_lands() -> void:
	for id: String in ["fantassin", "breche", "demain_9"]:
		var hero := _spawn(id)
		await _hold(hero, 150)
		await _hold(hero, 30, Vector2(0, -1))   # pire cas : le coup part en pleine course
		var inertia := hero.get_node("Body/Model").find_child("HeroInertia", true, false)
		var started := [false]
		hero.connect("attacked", func(_s: int) -> void: started[0] = true)
		await _hold(hero, 1, Vector2.ZERO, InputFrame.ATTACK)
		while not started[0]:
			await _hold(hero, 1)
		var windup := int((hero.get("_attack_runner").get("phases") as Array)[0])
		await _hold(hero, windup + 1)
		assert_float(float(inertia.call("residual"))).override_failure_message(id).is_less(0.2)
		hero.queue_free()
		await get_tree().process_frame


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


## Sur un écran plus rapide que la physique, le corps attend le tick suivant : la jambe d'appui ne tremble pas pour autant
## (le pied vissé au monde faisait sauter le genou de 12 cm un tick sur deux).
func test_running_legs_do_not_shake_between_physics_ticks() -> void:
	var fps := Engine.max_fps
	Engine.max_fps = 144
	var hero := _spawn("fantassin")
	await _hold(hero, 150)
	await _hold(hero, 40, Vector2(0, -1))
	var sk := hero.get_node("Body/Model").find_child("Skeleton3D", true, false) as Skeleton3D
	var seen := {"prev": null, "speed": -1.0, "worst": 0.0, "n": 0}
	var watch := func() -> void:
		var dt := get_process_delta_time()
		if Engine.is_in_physics_frame() or dt <= 0.0:
			return
		var knee := sk.global_transform * sk.get_bone_global_pose(sk.find_bone("mixamorig_LeftLeg")).origin - hero.global_position
		if seen["prev"] != null:
			var speed := (knee - (seen["prev"] as Vector3)).length() / dt
			if seen["speed"] >= 0.0:
				seen["worst"] = maxf(seen["worst"], absf(speed - float(seen["speed"])) * dt)
				seen["n"] += 1
			seen["speed"] = speed
		seen["prev"] = knee
	sk.skeleton_updated.connect(watch)
	await _hold(hero, 45, Vector2(0, -1))
	sk.skeleton_updated.disconnect(watch)
	Engine.max_fps = fps
	assert_int(seen["n"]).is_greater(20)
	assert_float(seen["worst"]).override_failure_message("saut de %.3f m" % seen["worst"]).is_less(0.06)


## Combo de Demain-9 : la jambe qui frappe ne finit pas le petit pas réflexe commencé avant le coup.
## Sinon ce pas tire le pied vers le sol pendant que le coup le lève (deux secousses d'un quart de tour par image).
func test_the_kicking_leg_drops_its_reflex_step() -> void:
	var hero := _spawn("demain_9")
	await _hold(hero, 150)
	var feet := hero.get_node("Body/Model").find_child("HeroFeet", true, false)
	var sk := feet.get_parent() as Skeleton3D
	var kicks := [0, 0]   # images de coup vues, images où la jambe qui frappe fait encore un pas
	var watch := func() -> void:
		var side: int = feet.get("kicking")
		var high: bool = side >= 0 and (feet.call("foot_position", side) as Vector3).y - hero.global_position.y > 0.4
		if high:
			kicks[0] += 1
			kicks[1] += int(feet.call("stepping", side))
	sk.skeleton_updated.connect(watch)
	((feet.get("_st") as Array)[1] as RefCounted).set("step", 0.0)   # pied droit en plein pas quand le coup part
	await _hold(hero, 20, Vector2.ZERO, InputFrame.ATTACK)
	sk.skeleton_updated.disconnect(watch)
	assert_int(kicks[0]).is_greater(3)
	assert_int(kicks[1]).is_equal(0)
