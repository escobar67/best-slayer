extends GdUnitTestSuite
## Couvre : Soigneur (2026-12-16, GDD IA ennemie § Soigneur) dans une arène d'essai — l'impulsion soigne un allié blessé
## (une fois par impulsion, borné aux PV max), jamais lui-même ; rien sans allié blessé ; une préparation interrompue
## ne soigne pas ; cadence `heal_interval` ; il fuit un héros proche ; filaments créés pendant la préparation puis
## libérés, sans aucun anneau ni disque au sol.

const Rng := preload("res://src/core/rng.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(16)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


## Le Soigneur loin du héros (pas de fuite), un Faucheur blessé à 3 m de lui.
func _setup_pair(ally_hp_ratio: float) -> Array:
	var healer: Node3D = arena.spawn("soigneur", Vector3(0, 0, -14.0))
	var ally: Node3D = arena.spawn("faucheur", Vector3(3.0, 0, -14.0))
	await arena.ticks(2)
	ally.set("health", float(ally.get("max_health")) * ally_hp_ratio)
	ally.set("move_speed", 0.0)   # l'allié reste à portée pendant l'essai
	healer.set("_cooldown", 0.0)
	return [healer, ally]


func _wait_phase(e: Node3D, phase: int, max_ticks: int) -> bool:
	for i in max_ticks:
		if int(e.get("ai_phase")) == phase:
			return true
		await arena.ticks(1)
	return false


func test_pulse_heals_a_wounded_ally_capped_at_max_health() -> void:
	var pair := await _setup_pair(0.5)
	var healer: Node3D = pair[0]
	var ally: Node3D = pair[1]
	var mx := float(ally.get("max_health"))
	var frac := float((healer.get("data") as Dictionary)["heal_fraction"])
	assert_bool(await _wait_phase(healer, P.WINDUP, 60)).is_true()
	assert_float(float(ally.get("health"))).is_equal_approx(mx * 0.5, 0.01)   # rien avant l'impulsion
	assert_bool(await _wait_phase(healer, P.RECOVER, 120)).is_true()
	assert_float(float(ally.get("health"))).is_equal_approx(mx * (0.5 + frac), 0.01)
	assert_float(float(ally.get("health"))).is_less_equal(mx)


func test_almost_full_ally_is_topped_up_not_overhealed() -> void:
	var pair := await _setup_pair(0.93)
	var healer: Node3D = pair[0]
	var ally: Node3D = pair[1]
	assert_bool(await _wait_phase(healer, P.RECOVER, 200)).is_true()
	assert_float(float(ally.get("health"))).is_equal_approx(float(ally.get("max_health")), 0.001)


func test_never_heals_himself_and_waits_without_wounded_allies() -> void:
	var healer: Node3D = arena.spawn("soigneur", Vector3(0, 0, -14.0))
	await arena.ticks(2)
	healer.set("health", float(healer.get("max_health")) * 0.3)
	healer.set("_cooldown", 0.0)
	await arena.ticks(90)
	assert_int(int(healer.get("ai_phase"))).is_not_equal(P.WINDUP)
	assert_float(float(healer.get("health"))).is_equal_approx(float(healer.get("max_health")) * 0.3, 0.001)


func test_interrupted_windup_heals_nobody() -> void:
	var pair := await _setup_pair(0.5)
	var healer: Node3D = pair[0]
	var ally: Node3D = pair[1]
	var before := float(ally.get("health"))
	assert_bool(await _wait_phase(healer, P.WINDUP, 60)).is_true()
	healer.call("interrupt_windup", null)
	await arena.ticks(90)
	assert_float(float(ally.get("health"))).is_equal_approx(before, 0.001)


func test_heals_at_the_data_cadence() -> void:
	var pair := await _setup_pair(0.2)
	var healer: Node3D = pair[0]
	var ally: Node3D = pair[1]
	var d: Dictionary = healer.get("data")
	var interval := float(d["heal_interval"])
	var gain := float(ally.get("max_health")) * float(d["heal_fraction"])
	# Une impulsion dès la préparation, puis plus rien pendant au moins 0,9 × heal_interval
	assert_bool(await _wait_phase(healer, P.RECOVER, 200)).is_true()
	var after_first := float(ally.get("health"))
	await arena.ticks(int(interval * 0.85 * 60.0))
	assert_float(float(ally.get("health"))).is_equal_approx(after_first, 0.001)
	await arena.ticks(int(interval * 0.5 * 60.0) + 120)
	assert_float(float(ally.get("health"))).is_equal_approx(after_first + gain, 0.01)


func test_flees_from_a_close_hero() -> void:
	var healer: Node3D = arena.spawn("soigneur", Vector3(0, 0, -3.0))
	await arena.ticks(30)
	var d0: float = (healer.global_position - arena.hero.global_position).length()
	await arena.ticks(40)
	assert_float((healer.global_position - arena.hero.global_position).length()).is_greater(d0 + 0.5)


func test_filaments_appear_during_windup_and_no_ground_ring() -> void:
	var pair := await _setup_pair(0.5)
	var healer: Node3D = pair[0]
	assert_bool(await _wait_phase(healer, P.WINDUP, 60)).is_true()
	await arena.ticks(5)
	var filaments: Array = healer.get("_filaments")
	assert_int(filaments.size()).is_equal(1)
	var tori := 0
	var planes := 0
	# Ce que le Soigneur pose : son corps et les effets ajoutés à l'arène (groupe « fx »)
	var made: Array = healer.find_children("*", "MeshInstance3D", true, false)
	for n in arena.get_children():
		if n is MeshInstance3D and (n as Node).is_in_group(&"fx"):
			made.append(n)
	assert_int(made.size()).is_greater(2)
	for n in made:
		var m := (n as MeshInstance3D).mesh
		if m is TorusMesh:
			tori += 1
		if m is PlaneMesh and not (m is QuadMesh):   # la barre de vie est un quad vertical, pas un disque au sol
			planes += 1
	assert_int(tori).is_equal(0)
	assert_int(planes).is_equal(0)
	assert_bool(await _wait_phase(healer, P.MOVE, 200)).is_true()
	await arena.ticks(2)
	assert_int((healer.get("_filaments") as Array).size()).is_equal(0)
