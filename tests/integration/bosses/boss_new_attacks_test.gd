extends GdUnitTestSuite
## Attaques réinventées des boss (GDD Boss scriptés, refonte 2026-11-18) : chaque attaque touche un héros placé dans
## sa zone et épargne un héros placé au contre. Le boss et le héros sont figés ; le test fait avancer l'attaque à la
## main, tick par tick, pour rester déterministe.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")

const TICK := 1.0 / 60.0
const ACTIVE := 3
const RECOVER := 4
const FAR := Vector3(60.0, 0.0, 60.0)

var arena: Node
var wm: Node
var player: Node3D


func before_test() -> void:
	Rng.begin_match(11)
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	player = get_tree().get_first_node_in_group("player") as Node3D
	player.set_physics_process(false)
	player.global_position = Vector3(0.0, 0.0, 0.0)


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


## Boss figé, entrée en scène passée, posé à `offset` du héros et tourné vers lui.
func _boss(boss_id: String, offset: Vector3) -> Node3D:
	var boss := (load("res://src/gameplay/bosses/%s.tscn" % boss_id) as PackedScene).instantiate() as Node3D
	arena.add_child(boss)
	await get_tree().physics_frame
	boss.set_physics_process(false)
	boss.call("_enter", 1)
	boss.global_position = player.global_position + offset
	await get_tree().physics_frame
	var to_hero := -offset.normalized()
	(boss.get_node("Body") as Node3D).rotation.y = atan2(-to_hero.x, -to_hero.z)
	boss.call("_refresh_heroes_cache")
	boss.set("_player", player)
	return boss


func _cfg(boss: Node3D, id: String) -> Dictionary:
	return ((boss.get("boss") as Dictionary)["attacks"] as Dictionary)[id]


func _begin(boss: Node3D, id: String) -> void:
	boss.call("_begin_attack", id)


## Relâche l'attaque préparée comme le fait la machine à états (ACTIVE si elle dure, sinon fin d'attaque).
func _release(boss: Node3D) -> void:
	if bool(boss.call("_on_release", str(boss.get("_attack")))):
		boss.call("_enter", ACTIVE)
	else:
		boss.call("_end_attack")


## Fait avancer le boss de `seconds` : phase active, entretien, ondes de choc ; les zones du monde vivent leur vie.
func _run(boss: Node3D, seconds: float) -> void:
	for i in int(ceil(seconds / TICK)):
		if int(boss.get("state")) == ACTIVE:
			boss.set("_state_ticks", int(boss.get("_state_ticks")) + 1)
			boss.call("_active_tick", TICK)
		boss.call("_boss_tick", TICK)
		boss.call("_update_shockwaves", TICK)
		await get_tree().physics_frame


func _hp() -> float:
	player.set("_hurt_ticks", 0)
	return float(player.get("health"))


## Déplace le héros et attend une frame de physique : les requêtes de forme lisent la position du serveur physique.
func _place_hero(at: Vector3) -> void:
	player.global_position = at
	player.set("velocity", Vector3.ZERO)
	await get_tree().physics_frame


# --- Le Contremaître ---------------------------------------------------------------------------------

func test_pilon_hits_the_marked_circle_and_spares_a_hero_outside() -> void:
	# Arrange
	var boss := await _boss("contremaitre", Vector3(4.0, 0.0, 0.0))
	_begin(boss, "pilon")
	await _place_hero(boss.get("_pilon_center"))
	var hp := _hp()
	# Act
	_release(boss)
	# Assert : touché dans le cercle
	assert_float(_hp()).is_less(hp)
	# Act : même attaque, héros loin du cercle
	boss.call("_cleanup_effects")
	_begin(boss, "pilon")
	await _place_hero(boss.global_position + FAR)
	hp = _hp()
	_release(boss)
	# Assert
	assert_float(_hp()).is_equal(hp)


func test_contremaitre_hurries_when_no_attack_can_reach_the_hero() -> void:
	# Arrange
	var boss := await _boss("contremaitre", Vector3(20.0, 0.0, 0.0))
	var data: Dictionary = boss.get("boss")
	var walk := float(boss.get("move_speed"))
	var far := float(data["rush_range"]) + 5.0
	# Act
	var rushing: Vector3 = boss.call("_idle_move", Vector3(-far, 0.0, 0.0), far)
	var walking: Vector3 = boss.call("_idle_move", Vector3(-8.0, 0.0, 0.0), 8.0)
	# Assert : plus vite hors de portée, pas normal à portée
	assert_float(rushing.length()).is_equal_approx(walk * float(data["rush_speed_mult"]), 0.001)
	assert_float(walking.length()).is_equal_approx(walk, 0.001)


func test_pilon_last_impact_sends_a_shockwave() -> void:
	# Arrange
	var boss := await _boss("contremaitre", Vector3(4.0, 0.0, 0.0))
	await _place_hero(boss.global_position + FAR)
	_begin(boss, "pilon")
	_release(boss)
	# Act : le temps des impacts restants
	var hits := int(_cfg(boss, "pilon")["hits"])
	await _run(boss, float(_cfg(boss, "pilon")["interval"]) * float(hits) + 0.2)
	# Assert : tous les impacts sont partis, l'attaque est finie, une onde court
	assert_int(int(boss.get("_pilon_done"))).is_equal(hits)
	assert_int(int(boss.get("state"))).is_equal(RECOVER)
	assert_int((boss.get("_waves") as Array).size()).is_equal(1)


func test_chain_spares_a_hero_hugging_the_boss_and_a_jumping_one() -> void:
	# Arrange
	var boss := await _boss("contremaitre", Vector3(6.0, 0.0, 0.0))
	var cfg := _cfg(boss, "chain")
	var full := float(cfg["turn_time"]) * float(cfg["turns"]) + 0.1
	# Act : dans la couronne, au sol
	_begin(boss, "chain")
	var hp := _hp()
	_release(boss)
	await _run(boss, full)
	# Assert
	assert_float(_hp()).is_less(hp)
	# Act : collé à lui, dans le rayon intérieur
	await _place_hero(boss.global_position + Vector3(-(float(cfg["inner"]) - 1.5), 0.0, 0.0))
	_begin(boss, "chain")
	hp = _hp()
	_release(boss)
	await _run(boss, full)
	assert_float(_hp()).is_equal(hp)
	# Act : dans la couronne mais en l'air
	await _place_hero(boss.global_position + Vector3(-6.0, float(cfg["jump_height"]) + 0.6, 0.0))
	_begin(boss, "chain")
	hp = _hp()
	_release(boss)
	await _run(boss, full)
	assert_float(_hp()).is_equal(hp)


func test_missed_hook_leaves_the_boss_anchored_then_free() -> void:
	# Arrange : le grappin vise le héros, qui sort de la ligne avant le départ du crochet
	var boss := await _boss("contremaitre", Vector3(10.0, 0.0, 0.0))
	var cfg := _cfg(boss, "hook")
	_begin(boss, "hook")
	await _place_hero(boss.global_position + Vector3(0.0, 0.0, 12.0))
	var hp := _hp()
	# Act
	_release(boss)
	await _run(boss, float(cfg["range"]) / float(cfg["speed"]) + 0.2)
	# Assert : raté, il reste ancré (fenêtre de punition)
	assert_float(_hp()).is_equal(hp)
	assert_str(str(boss.get("_hook_step"))).is_equal("anchored")
	assert_int(int(boss.get("state"))).is_equal(ACTIVE)
	# Act : la fenêtre se termine
	await _run(boss, float(cfg["anchor_time"]) + 0.1)
	assert_str(str(boss.get("_hook_step"))).is_equal("")
	assert_int(int(boss.get("state"))).is_not_equal(ACTIVE)


func test_hook_pulls_a_caught_hero_in_front_of_the_boss() -> void:
	# Arrange
	var boss := await _boss("contremaitre", Vector3(10.0, 0.0, 0.0))
	var cfg := _cfg(boss, "hook")
	_begin(boss, "hook")
	var hp := _hp()
	# Act
	_release(boss)
	await _run(boss, 1.2)
	# Assert : touché, tiré près de lui, et le coup de pilon suit
	assert_float(_hp()).is_less(hp)
	assert_float(player.global_position.distance_to(boss.global_position)).is_less(float(cfg["pull_to"]) + 1.5)
	assert_str(str(boss.get("_attack"))).is_equal("pilon")


func test_furnace_burns_its_lanes_then_leaves_the_boss_exposed() -> void:
	# Arrange
	var boss := await _boss("contremaitre", Vector3(8.0, 0.0, 0.0))
	var cfg := _cfg(boss, "furnace")
	_begin(boss, "furnace")
	var lanes: Array = boss.get("_lanes")
	assert_int(lanes.size()).is_equal(int(cfg["lanes"]))
	await _place_hero(boss.global_position + (lanes[0] as Vector3) * 6.0)
	var hp := _hp()
	# Act
	_release(boss)
	# Assert : dans un couloir, brûlé
	assert_float(_hp()).is_less(hp)
	# Act : entre deux couloirs
	await _place_hero(boss.global_position + ((lanes[0] as Vector3) + (lanes[1] as Vector3)).normalized() * 6.0)
	hp = _hp()
	await _run(boss, float(cfg["burn_time"]) + 0.1)
	# Assert : épargné ; puis il est essoufflé
	assert_float(_hp()).is_equal(hp)
	assert_float(float(boss.get("_spent_left"))).is_greater(float(cfg["exhausted"]) - 0.2)
	assert_int(int(boss.get("state"))).is_equal(RECOVER)


# --- Contremaître : Bélier et Chute de la presse (audit AAA point 14, 2026-12-11) --------------------------

const Contremaitre := preload("res://src/gameplay/bosses/contremaitre.gd")


## Fait courir la charge : le boss figé avance comme le ferait sa physique (vitesse renvoyée, puis move_and_slide).
func _run_moving(boss: Node3D, seconds: float) -> void:
	var body := boss as CharacterBody3D
	for i in int(ceil(seconds / TICK)):
		if int(boss.get("state")) != ACTIVE:
			return
		boss.set("_state_ticks", int(boss.get("_state_ticks")) + 1)
		var v: Vector3 = boss.call("_active_tick", TICK)
		body.velocity = Vector3(v.x, 0.0, v.z)
		body.move_and_slide()
		boss.call("_boss_tick", TICK)
		boss.call("_update_shockwaves", TICK)
		await get_tree().physics_frame


func test_ram_crosses_the_corridor_hits_the_hero_on_it_then_stays_stuck() -> void:
	# Arrange : le héros à 12 m devant lui, sur l'axe
	var boss := await _boss("contremaitre", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "ram")
	var start := boss.global_position
	_begin(boss, "ram")
	assert_float(float(boss.get("_ram_len"))).is_greater_equal(12.0)
	var hp := _hp()
	# Act
	_release(boss)
	await _run_moving(boss, 4.0)
	# Assert : touché, il est passé au-delà du héros, puis il reste coincé (fenêtre de punition)
	assert_float(_hp()).is_less(hp)
	var dir: Vector3 = boss.get("_ram_dir")
	assert_float((boss.global_position - start).dot(dir)).is_greater(13.0)
	assert_int(int(boss.get("state"))).is_equal(RECOVER)
	assert_str(str(boss.get("anim_clip"))).is_equal("spent")
	assert_float(float(boss.get("_stuck_left"))).is_greater(float(cfg["stuck"]) - 0.2)
	assert_int(int((boss as CharacterBody3D).collision_mask)).is_equal(5)


func test_ram_spares_a_hero_beside_its_corridor() -> void:
	# Arrange
	var boss := await _boss("contremaitre", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "ram")
	_begin(boss, "ram")
	var dir: Vector3 = boss.get("_ram_dir")
	await _place_hero(boss.global_position + dir * 8.0 + dir.cross(Vector3.UP) * (float(cfg["width"]) * 0.5 + 3.0))
	var hp := _hp()
	# Act
	_release(boss)
	await _run_moving(boss, 4.0)
	# Assert : la charge passe à côté ; l'onde du crash (au bout du couloir) ne l'atteint pas
	assert_float(_hp()).is_equal(hp)


func test_ram_length_stops_before_the_wall_and_the_arena_edge() -> void:
	var cfg := {"max_length": 40.0, "min_length": 10.0, "wall_margin": 2.5}
	# Sans mur : bord du carré (30 m) moins la marge
	assert_float(Contremaitre.ram_length(Vector3.ZERO, Vector3.RIGHT, -1.0, 30.0, cfg)).is_equal_approx(27.5, 0.001)
	# Mur à 20 m : avant le mur
	assert_float(Contremaitre.ram_length(Vector3.ZERO, Vector3.RIGHT, 20.0, 30.0, cfg)).is_equal_approx(17.5, 0.001)
	# Collé au mur : jamais moins que min_length (il s'y écrase aussitôt)
	assert_float(Contremaitre.ram_length(Vector3(29.0, 0.0, 0.0), Vector3.RIGHT, 1.0, 30.0, cfg)).is_equal(10.0)


func test_leap_lands_on_the_hero_spot_from_high_up_and_hurts_him() -> void:
	# Arrange
	var boss := await _boss("contremaitre", Vector3(10.0, 0.0, 0.0))
	var cfg := _cfg(boss, "leap")
	boss.call("_begin_attack", "leap")
	var target := player.global_position
	var hp := _hp()
	# Act : mi-vol
	_release(boss)
	await _run(boss, float(cfg["air_time"]) * 0.5)
	# Assert : il est en l'air, haut
	assert_float(boss.global_position.y).is_greater(float(cfg["height"]) * 0.8)
	# Act : atterrissage
	await _run(boss, float(cfg["air_time"]) * 0.5 + 0.1)
	# Assert : posé sur la zone du héros, qui est touché ; l'attaque est finie
	assert_float(Vector2(boss.global_position.x - target.x, boss.global_position.z - target.z).length()).is_less(0.5)
	assert_float(_hp()).is_less(hp)
	assert_int(int(boss.get("state"))).is_equal(RECOVER)


func test_leap_spares_a_hero_who_left_the_frozen_zone() -> void:
	# Arrange : zone posée sous le héros, qui s'en va loin
	var boss := await _boss("contremaitre", Vector3(10.0, 0.0, 0.0))
	var cfg := _cfg(boss, "leap")
	boss.call("_begin_attack", "leap")
	await _place_hero(boss.global_position + FAR)
	var hp := _hp()
	# Act
	_release(boss)
	await _run(boss, float(cfg["air_time"]) + float(cfg["ring_time"]) + 0.2)
	# Assert
	assert_float(_hp()).is_equal(hp)


# --- La Mère-Crachat ---------------------------------------------------------------------------------

func test_mortar_puddles_never_exceed_the_cap() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "mortar")
	await _place_hero(boss.global_position + FAR)
	# Act : trois mortiers de suite
	for i in 3:
		_begin(boss, "mortar")
		_release(boss)
		await _run(boss, float(cfg["flight"]) + 0.1)
	# Assert
	assert_int(int(cfg["count"]) * 3).is_greater(int(cfg["puddles_max"]))
	assert_int(int(boss.call("puddle_count"))).is_equal(int(cfg["puddles_max"]))


func test_mortar_announced_then_interrupted_never_lands() -> void:
	# Arrange : le héros est au centre du premier impact annoncé
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "mortar")
	_begin(boss, "mortar")
	var bursts: Array = (boss.get("_bursts") as Array).duplicate()
	assert_int(bursts.size()).is_equal(int(cfg["count"]))
	var hp := _hp()
	# Act : étourdie pendant la préparation (œufs brisés, jauge pleine)
	boss.call("add_stagger", 100000.0)
	await _run(boss, float(cfg["windup"]) + float(cfg["flight"]) + 0.3)
	# Assert : aucun impact, aucune flaque
	assert_float(_hp()).is_equal(hp)
	assert_int(int(boss.call("puddle_count"))).is_equal(0)
	for zone: Variant in bursts:
		assert_bool(is_instance_valid(zone)).is_false()


func test_mortar_aimed_at_a_hero_on_the_edge_stays_inside_the_arena() -> void:
	# Arrange : héros collé au bord
	var boss := await _boss("mere_crachat", Vector3(-12.0, 0.0, 0.0))
	var edge := float(boss.get("arena_edge"))
	await _place_hero(Vector3(edge - 0.5, 0.0, edge - 0.5))
	# Act
	_begin(boss, "mortar")
	# Assert : chaque impact (donc chaque flaque) reste atteignable
	var limit := edge - float(_cfg(boss, "mortar")["radius"])
	for spot: Vector3 in boss.get("_spots"):
		assert_float(absf(spot.x)).is_less_equal(limit + 0.001)
		assert_float(absf(spot.z)).is_less_equal(limit + 0.001)


func test_cubes_aimed_at_a_hero_on_the_edge_stay_inside_the_arena() -> void:
	# Arrange
	var boss := await _boss("grand_recycleur", Vector3(-12.0, 0.0, 0.0))
	var edge := float(boss.get("arena_edge"))
	await _place_hero(Vector3(edge - 0.5, 0.0, -edge + 0.5))
	# Act
	_begin(boss, "cubes")
	# Assert
	var limit := edge - float(_cfg(boss, "cubes")["size"])
	for spot: Vector3 in boss.get("_spots"):
		assert_float(absf(spot.x)).is_less_equal(limit + 0.001)
		assert_float(absf(spot.z)).is_less_equal(limit + 0.001)


func test_gulp_swallows_every_puddle_and_turns_them_into_orbs() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	await _place_hero(boss.global_position + FAR)
	for i in 2:
		_begin(boss, "mortar")
		_release(boss)
		await _run(boss, float(_cfg(boss, "mortar")["flight"]) + 0.1)
	assert_int(int(boss.call("puddle_count"))).is_equal(10)
	# Act
	_begin(boss, "gulp")
	_release(boss)
	# Assert : l'arène est nettoyée, 10 flaques = 4 orbes
	assert_int(int(boss.call("puddle_count"))).is_equal(0)
	assert_int(int(boss.get("_gulp_orbs"))).is_equal(4)


func test_gulp_pulls_a_hero_towards_her() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	_begin(boss, "gulp")
	_release(boss)
	var before := player.global_position.distance_to(boss.global_position)
	# Act
	await _run(boss, 1.0)
	# Assert
	assert_float(player.global_position.distance_to(boss.global_position)).is_less(before - 2.0)


func test_broken_egg_staggers_her_and_does_not_hatch() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "brood")
	_begin(boss, "brood")
	_release(boss)
	var eggs: Array = boss.get("_eggs")
	assert_int(eggs.size()).is_equal(int(cfg["eggs"]))
	var gauge: RefCounted = boss.get("stagger_gauge")
	var before := float(gauge.get("value"))
	# Act : un héros casse un œuf
	var egg := eggs[0] as Node3D
	Combat.hit(egg, float(cfg["egg_health"]) * 100.0, player.global_position, 0.0, {"team": "hero", "damage_stat": 1.0})
	# Assert
	assert_bool(bool(egg.get("is_dead"))).is_true()
	assert_int((boss.get("_eggs") as Array).size()).is_equal(int(cfg["eggs"]) - 1)
	assert_float(float(gauge.get("value"))).is_equal(before + float(cfg["egg_stagger"]))


func test_intact_eggs_hatch_after_their_delay() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	_begin(boss, "brood")
	_release(boss)
	# Act
	await _run(boss, float(_cfg(boss, "brood")["hatch_time"]) + 0.2)
	# Assert : plus d'œufs, ils ont éclos
	assert_int((boss.get("_eggs") as Array).size()).is_equal(0)


## Fait vivre la préparation (visée du laser) de `from_s` à `to_s` secondes, tick par tick, comme la machine à états.
func _windup(boss: Node3D, from_s: float, to_s: float) -> void:
	var total := float(boss.get("_windup"))
	var tick := int(round(from_s / TICK))
	while tick * TICK < to_s:
		tick += 1
		boss.set("_state_ticks", tick)
		boss.call("_windup_visual", clampf(tick * TICK / total, 0.0, 1.0), TICK, Vector3.ZERO)
		await get_tree().physics_frame


## Laser verrouillé (Juan David, 2026-12-10) : la cible suit le héros, se fige, puis un laser traverse l'arène.
func test_jet_locks_on_the_hero_and_hits_one_who_stays() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "jet")
	_begin(boss, "jet")
	var hp := _hp()
	# Act : préparation complète, héros immobile, puis tir
	await _windup(boss, 0.0, float(boss.get("_windup")))
	_release(boss)
	await _run(boss, float(cfg["beam_time"]) + 0.1)
	# Assert
	assert_bool(bool(boss.get("_locked"))).is_true()
	assert_float(_hp()).is_less(hp)


func test_jet_target_follows_the_hero_until_it_locks() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "jet")
	_begin(boss, "jet")
	# Act : le héros se décale de 4 m pendant la visée
	await _place_hero(player.global_position + Vector3(0.0, 0.0, 4.0))
	await _windup(boss, 0.0, float(cfg["lock_time"]) + TICK)
	# Assert : la cible l'a rejoint, puis s'est figée
	var lock: Vector3 = boss.get("_lock_point")
	assert_float(Vector2(lock.x, lock.z).distance_to(Vector2(player.global_position.x, player.global_position.z))).is_less(0.3)
	assert_bool(bool(boss.get("_locked"))).is_true()
	# La cible est verticale, au niveau du buste du héros, pas un cercle au sol (3e retour de Juan David)
	await get_tree().process_frame
	var reticle := boss.get("_reticle") as Node3D
	assert_float(reticle.global_position.y).is_equal_approx(float((cfg["reticle"] as Dictionary)["height"]), 0.01)
	assert_bool(reticle.get("mesh") is QuadMesh).is_true()


func test_jet_beam_crosses_the_arena_past_the_target() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "jet")
	_begin(boss, "jet")
	await _windup(boss, 0.0, float(cfg["lock_time"]) + TICK)
	# Act : après le verrou, le héros recule de 8 m dans l'axe, bien au-delà de la cible
	var dir: Vector3 = boss.get("_jet_dir")
	await _place_hero(player.global_position + dir * 8.0)
	var hp := _hp()
	await _windup(boss, float(cfg["lock_time"]) + TICK, float(boss.get("_windup")))
	_release(boss)
	await _run(boss, float(cfg["beam_time"]) + 0.1)
	# Assert : le faisceau l'atteint quand même (il ne s'arrête pas au point visé)
	assert_float(float(boss.get("_jet_len"))).is_greater(20.0)
	assert_float(_hp()).is_less(hp)


func test_jet_misses_a_hero_who_steps_out_after_the_lock() -> void:
	# Arrange
	var boss := await _boss("mere_crachat", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "jet")
	_begin(boss, "jet")
	await _windup(boss, 0.0, float(cfg["lock_time"]) + TICK)
	var locked_at: Vector3 = boss.get("_lock_point")
	# Act : une fois la cible figée, il sort du faisceau sur le côté pendant le temps d'esquive
	await _place_hero(player.global_position + Vector3(0.0, 0.0, float(cfg["width"]) * 0.5 + 1.5))
	var hp := _hp()
	await _windup(boss, float(cfg["lock_time"]) + TICK, float(boss.get("_windup")))
	_release(boss)
	await _run(boss, float(cfg["beam_time"]) + 0.1)
	# Assert : la cible n'a plus bougé, le tir l'a manqué
	assert_vector(boss.get("_lock_point")).is_equal_approx(locked_at, Vector3.ONE * 0.001)
	assert_float(_hp()).is_equal(hp)


# --- Le Grand Recycleur ------------------------------------------------------------------------------

func test_press_crushes_the_front_rectangle_only() -> void:
	# Arrange
	var boss := await _boss("grand_recycleur", Vector3(7.0, 0.0, 0.0))
	_begin(boss, "press")
	var hp := _hp()
	# Act
	_release(boss)
	# Assert : devant lui, écrasé
	assert_float(_hp()).is_less(hp)
	# Act : sorti par le côté pendant la préparation
	_begin(boss, "press")
	await _place_hero(boss.global_position + Vector3(-7.0, 0.0, float(_cfg(boss, "press")["width"]) * 0.5 + 2.0))
	hp = _hp()
	_release(boss)
	assert_float(_hp()).is_equal(hp)


func test_cubes_stay_in_the_arena_up_to_the_cap() -> void:
	# Arrange
	var boss := await _boss("grand_recycleur", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "cubes")
	await _place_hero(boss.global_position + FAR)
	# Act
	for i in 3:
		_begin(boss, "cubes")
		_release(boss)
	# Assert
	assert_int(int(cfg["count"]) * 3).is_greater(int(cfg["max"]))
	assert_int(int(boss.call("cube_count"))).is_equal(int(cfg["max"]))


func test_magnet_needs_cubes_then_pulls_them_back_and_destroys_them() -> void:
	# Arrange
	var boss := await _boss("grand_recycleur", Vector3(12.0, 0.0, 0.0))
	assert_bool(bool(boss.call("_can_use", "magnet", 5.0))).is_false()
	_begin(boss, "cubes")
	_release(boss)
	assert_bool(bool(boss.call("_can_use", "magnet", 5.0))).is_true()
	await _place_hero(boss.global_position + FAR)
	# Act
	_begin(boss, "magnet")
	_release(boss)
	await _run(boss, 3.0)
	# Assert
	assert_int(int(boss.call("cube_count"))).is_equal(0)
	assert_int((boss.get("_pulled") as Array).size()).is_equal(0)


## Régression (mesure « partie chargée », 2026-12-02) : un cube détruit pendant qu'il est rappelé (scie, coups du héros)
## faisait échouer `item["node"] as Node3D` à chaque tick : erreur en boucle et les autres cubes restaient figés.
func test_magnet_keeps_pulling_when_a_pulled_cube_is_destroyed() -> void:
	# Arrange : des cubes posés puis rappelés par l'aimant
	var boss := await _boss("grand_recycleur", Vector3(12.0, 0.0, 0.0))
	_begin(boss, "cubes")
	_release(boss)
	await _place_hero(boss.global_position + FAR)
	_begin(boss, "magnet")
	_release(boss)
	var pulled: Array = boss.get("_pulled")
	assert_int(pulled.size()).is_greater(1)
	# Act : le premier cube rappelé est détruit en route
	((pulled[0] as Dictionary)["node"] as Node).free()
	await _run(boss, 3.0)
	# Assert : les autres cubes arrivent quand même, la liste se vide
	assert_int((boss.get("_pulled") as Array).size()).is_equal(0)


func test_saw_cuts_a_grounded_hero_and_passes_under_a_jumping_one() -> void:
	# Arrange
	var boss := await _boss("grand_recycleur", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "saws")
	_begin(boss, "saws")
	_release(boss)
	var saw: Dictionary = (boss.get("_saws") as Array)[0]
	var path := (saw["node"] as Node3D).global_position + (saw["dir"] as Vector3) * 5.0
	await _place_hero(Vector3(path.x, 0.0, path.z))
	var hp := _hp()
	# Act
	await _run(boss, 1.0)
	# Assert
	assert_float(_hp()).is_less(hp)
	# Act : un héros en l'air sur le chemin de la seconde scie
	saw = (boss.get("_saws") as Array)[1]
	path = (saw["node"] as Node3D).global_position + (saw["dir"] as Vector3) * 5.0
	await _place_hero(Vector3(path.x, float(cfg["jump_height"]) + 0.6, path.z))
	hp = _hp()
	await _run(boss, 1.0)
	assert_float(_hp()).is_equal(hp)


func test_meltdown_sends_three_waves_then_exposes_the_boss() -> void:
	# Arrange
	var boss := await _boss("grand_recycleur", Vector3(12.0, 0.0, 0.0))
	var cfg := _cfg(boss, "meltdown")
	await _place_hero(boss.global_position + FAR)
	_begin(boss, "meltdown")
	# Act
	_release(boss)
	# Assert
	assert_int((boss.get("_waves") as Array).size()).is_equal((cfg["waves"] as Array).size())
	# Act : jusqu'à la fin des ondes
	await _run(boss, float((cfg["waves"] as Array).back()) + float(cfg["settle"]) + 0.1)
	assert_int(int(boss.get("state"))).is_equal(RECOVER)
	assert_float(float(boss.get("_exposed_left"))).is_greater(float(cfg["exposed"]) - 0.2)


# --- L'Astrarique ------------------------------------------------------------------------------------

func test_astrarique_is_closed_until_an_attack_ends_then_opens() -> void:
	# Arrange
	var boss := await _boss("astrarique", Vector3(10.0, 0.0, 0.0))
	assert_bool(bool(boss.call("is_guard_closed"))).is_true()
	await _place_hero(boss.global_position + FAR)
	_begin(boss, "alignment")
	assert_bool(bool(boss.call("is_guard_closed"))).is_true()
	# Act
	_release(boss)
	await _run(boss, float(_cfg(boss, "alignment")["beam_time"]) + 0.1)
	# Assert : elle s'ouvre pendant la récupération
	assert_int(int(boss.get("state"))).is_equal(RECOVER)
	assert_bool(bool(boss.call("is_guard_closed"))).is_false()


## Régression (Juan David, 2026-12-10 : « je ne vois pas sa vie baisser lorsque je le tape ») : fermée, elle était
## intouchable. Elle encaisse maintenant `guard > closed_damage_mult` des dégâts fermée, et tout ouverte.
func test_astrarique_closed_takes_reduced_damage_and_open_takes_full() -> void:
	# Arrange
	Rng.authority_override = 1
	var boss := await _boss("astrarique", Vector3(10.0, 0.0, 0.0))
	var mult := float((boss.get("boss") as Dictionary)["guard"]["closed_damage_mult"])
	var base := 100.0
	var before := float(boss.get("health"))
	# Act : un coup fermée, puis un coup ouverte (récupération)
	var closed_dmg := Combat.hit(boss, base, player.global_position)
	var after_closed := float(boss.get("health"))
	boss.call("_enter", RECOVER)
	var open_dmg := Combat.hit(boss, base, player.global_position)
	# Assert
	assert_int(closed_dmg).is_greater(0)
	assert_float(before - after_closed).is_greater(0.0)
	assert_int(open_dmg).is_greater(closed_dmg * 5)
	assert_float(float(closed_dmg) / float(open_dmg)).is_equal_approx(mult, 0.05)


func test_alignment_beam_hits_the_axis_and_spares_a_hero_off_it() -> void:
	# Arrange
	var boss := await _boss("astrarique", Vector3(10.0, 0.0, 0.0))
	_begin(boss, "alignment")
	var hp := _hp()
	# Act : resté sur l'axe
	_release(boss)
	await _run(boss, 0.1)
	# Assert
	assert_float(_hp()).is_less(hp)
	# Act : sorti de l'axe pendant la préparation
	boss.call("_cleanup_effects")
	_begin(boss, "alignment")
	var side := (boss.get("_axis_dir") as Vector3).cross(Vector3.UP).normalized()
	await _place_hero(player.global_position + side * (float(_cfg(boss, "alignment")["width"]) + 2.0))
	hp = _hp()
	_release(boss)
	await _run(boss, 0.1)
	assert_float(_hp()).is_equal(hp)


func test_dial_blasts_lit_quarters_first_then_the_others() -> void:
	# Arrange
	var boss := await _boss("astrarique", Vector3(8.0, 0.0, 0.0))
	var cfg := _cfg(boss, "dial")
	_begin(boss, "dial")
	var start := float(boss.get("_dial_start"))
	var width := TAU / float(cfg["sectors"])
	var centre := Vector3(boss.global_position.x, 0.0, boss.global_position.z)
	# Héros au milieu du secteur 1 : éteint au premier temps, allumé au second
	await _place_hero(centre + Vector3(cos(start + width * 1.5), 0.0, sin(start + width * 1.5)) * 6.0)
	var hp := _hp()
	# Act : première détonation
	_release(boss)
	# Assert
	assert_float(_hp()).is_equal(hp)
	# Act : seconde détonation
	await _run(boss, float(cfg["second_delay"]) + 0.1)
	assert_float(_hp()).is_less(hp)


func test_orbits_orb_hits_a_hero_standing_on_its_ring() -> void:
	# Arrange
	var boss := await _boss("astrarique", Vector3(10.0, 0.0, 0.0))
	var ring: Dictionary = (_cfg(boss, "orbits")["rings"] as Array)[0]
	_begin(boss, "orbits")
	var centre := Vector3(boss.global_position.x, 0.0, boss.global_position.z)
	await _place_hero(centre + Vector3(float(ring["radius"]), 0.0, 0.0))
	var hp := _hp()
	# Act : un tour complet de l'anneau intérieur passe forcément sur lui
	_release(boss)
	await _run(boss, minf(360.0 / absf(float(ring["speed_deg"])), float(_cfg(boss, "orbits")["duration"]) - 0.1))
	# Assert
	assert_float(_hp()).is_less(hp)


func test_pendulum_swings_every_announced_line() -> void:
	# Arrange
	var boss := await _boss("astrarique", Vector3(10.0, 0.0, 0.0))
	var cfg := _cfg(boss, "pendulum")
	_begin(boss, "pendulum")
	var hp := _hp()
	# Act : le héros ne bouge pas
	_release(boss)
	await _run(boss, float(cfg["gap"]) * float(cfg["lines"]) + float(cfg["line_telegraph"]) + 0.3)
	# Assert : touché, toutes les lignes ont frappé, l'attaque est finie
	assert_float(_hp()).is_less(hp)
	assert_int(int(boss.get("_lines_made"))).is_equal(int(cfg["lines"]))
	assert_int(int(boss.get("state"))).is_equal(RECOVER)
