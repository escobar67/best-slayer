extends GdUnitTestSuite
## Sur un vrai héros (2026-12-30) : le dernier coup du combo laisse une trace au sol, les autres non ; la lame du
## Fantassin monte coup après coup ; l'ultime aspire l'énergie sans changer sa préparation.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const GroundScars := preload("res://src/vfx/ground_scars.gd")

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


func _tick(hero: CharacterBody3D, buttons := 0) -> void:
	hero.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(hero.get("pivot").rotation.y), buttons))
	await get_tree().physics_frame


func test_only_the_last_hit_scars_the_ground() -> void:
	for id: String in ["fantassin", "breche", "severe", "demain_9"]:
		var hero := _spawn(id)
		for i in 60:
			await _tick(hero)
		var steps: Array[int] = []
		hero.connect("attacked", func(step: int) -> void: steps.append(step))
		var early := -1
		for i in 200:
			await _tick(hero, InputFrame.ATTACK if i % 3 == 0 and steps.size() < 3 else 0)
			if steps.size() == 2 and early < 0:
				early = GroundScars.alive(_world)
		assert_array(steps).override_failure_message("%s : %s" % [id, steps]).is_equal([0, 1, 2])
		assert_int(early).override_failure_message(id).is_equal(0)
		assert_int(GroundScars.alive(_world)).override_failure_message(id).is_greater(0)
		hero.queue_free()
		_world.get_node(GroundScars.HOLDER).free()   # les traces du héros précédent ne comptent pas pour le suivant
		await get_tree().process_frame


func test_blade_heat_follows_the_combo() -> void:
	var hero := _spawn("fantassin")
	for i in 60:
		await _tick(hero)
	var heat: Node = hero.get("_hit_fx").get("blade_heat")
	assert_object(heat).is_not_null()
	var peaks := {}
	var at := [-1]
	hero.connect("attacked", func(step: int) -> void: at[0] = step)
	for i in 110:
		await _tick(hero, InputFrame.ATTACK if i % 3 == 0 and at[0] < 2 else 0)
		if at[0] >= 0:
			peaks[at[0]] = maxf(float(peaks.get(at[0], 0.0)), float(heat.get("heat")))
	assert_array(peaks.keys()).contains([0, 1, 2])
	assert_float(peaks[1]).is_greater(peaks[0])
	assert_float(peaks[2]).is_greater(peaks[1])
	for i in 150:
		await _tick(hero)
	assert_float(float(heat.get("heat"))).is_equal(0.0)


## Lame encore chaude après un combo : la sentence et le coup plongeant gardent leur propre éclat.
func test_a_special_hit_still_flashes_on_a_warm_blade() -> void:
	var hero := _spawn("fantassin")
	for i in 60:
		await _tick(hero)
	var fx: Node = hero.get("_hit_fx")
	fx.get("blade_heat").call("strike", 2, true)
	fx.get("blade_heat").set("_flash", 0.0)
	fx.call("pulse_sword", 4.0)
	assert_float(float(fx.get("blade_heat").get("_flash"))).is_greater(0.2)
	assert_object(fx.get("_sword_pulse")).is_null()   # une seule main sur la matière : pas d'animation concurrente


## Entre deux coups d'un combo, la lame ne remonte jamais toute seule (deux animations se la disputaient).
func test_blade_never_brightens_between_two_hits() -> void:
	var hero := _spawn("fantassin")
	for i in 60:
		await _tick(hero)
	var mat: StandardMaterial3D = hero.get("_hit_fx").get("_sword_energy")
	var hits := [0]
	hero.connect("attacked", func(_s: int) -> void: hits[0] += 1)
	await _tick(hero, InputFrame.ATTACK)
	for i in 8:
		await _tick(hero)
	var last := mat.emission_energy_multiplier
	for i in 60:
		await _tick(hero)
		assert_float(mat.emission_energy_multiplier).is_less_equal(last + 0.02)
		last = mat.emission_energy_multiplier
	assert_int(hits[0]).is_equal(1)


## Les deux remparts de Brèche sont ses armes : l'énergie de l'ultime se partage entre eux.
func test_breche_draws_energy_into_both_ramparts() -> void:
	var hero := _spawn("breche")
	for i in 60:
		await _tick(hero)
	hero.get("_hit_fx").call("draw_ultimate_energy", 0.5)
	var draws := _world.get_children().filter(func(n: Node) -> bool: return n.get_script() == preload("res://src/vfx/energy_draw.gd"))
	assert_int(draws.size()).is_equal(2)


func test_ultimate_draws_energy_for_its_windup_only() -> void:
	var hero := _spawn("fantassin")
	for i in 60:
		await _tick(hero)
	hero.set("ult_charge", hero.call("ult_max"))
	await _tick(hero, InputFrame.ULTIMATE)
	await _tick(hero)
	assert_int(_world.find_children("EnergieAspiree*", "", false, false).size()).is_equal(1)
	for i in 90:
		await _tick(hero)
	assert_array(_world.find_children("EnergieAspiree*", "", false, false)).is_empty()
