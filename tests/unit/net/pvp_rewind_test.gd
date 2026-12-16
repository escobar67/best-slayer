extends GdUnitTestSuite
## Compensation de latence héros → héros du Débordement (lot 10 du plan PvP, `pvp_rewind.gd` + `hit_query.gd`) :
## durée du recul (RTT + interpolation PvP + tampon d'entrées, plafonnée), et effet sur une vraie requête de coup : un
## invité qui porte un COUP DIRECT là où il VOYAIT un adversaire le touche tant que ce passé tient dans le plafond, pas
## au-delà ; projectiles (tête chercheuse), effets différés (Second souffle), hôte, bots, coéquipiers et monstres sont
## jugés au présent ; la fenêtre de duel est jugée au tick rembobiné. Ordre réel de la session : `record` (fin du tick
## précédent), puis le déplacement du tick, puis la requête.

const PvpRewind := preload("res://src/net/pvp_rewind.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

const CFG := {"pvp_interp_delay_ms": 66, "pvp_rewind_max_ms": 150, "prediction_buffer_target": 2.0, "snapshot_hz": 20}
const TICK_MS := 1000.0 / 60.0
const HOST_SLOT := 1
const GUEST_SLOT := 2
const MATE_SLOT := 4
## Invité à 100 ms d'aller-retour : 100 + 100 (2 périodes à 20 /s) + 33 = 233 ms, plafonné à 150 ms = 9 ticks.
const RTT_MS := 100.0
const CAP_TICKS := 9
const BEYOND_TICKS := 18
## La cible court à 6 m/s le long de X : 0,1 m par tick.
const STEP_M := 0.1
const TICKS := 30
const BODY_RADIUS := 0.4
const BODY_HEIGHT := 1.8
const AIM_RADIUS := 0.2
const CHEST := Vector3(0.0, 0.9, 0.0)


class FakeServer extends Node:
	var tick := 0


class Packet extends RefCounted:
	var source: Node


class Body extends CharacterBody3D:
	var slot := 0
	var pvp_team := ""
	var hero_id := "essai"

	func _init(p_slot: int, team: String, layer: int) -> void:
		slot = p_slot
		pvp_team = team
		collision_layer = layer
		collision_mask = 0
		var shape := CollisionShape3D.new()
		var capsule := CapsuleShape3D.new()
		capsule.radius = BODY_RADIUS
		capsule.height = BODY_HEIGHT
		shape.shape = capsule
		shape.position = CHEST
		add_child(shape)


var rewind: RefCounted
var victim: Body
var guest: Body
var mate: Body
var monster: Body
var server: FakeServer
var world: World3D
## Position de la cible à la FIN de chaque tick (indice = tick).
var track: Array[Vector3] = []


func before_test() -> void:
	PvpHeroCombat.reset_match_state()
	HitQuery.pvp_active = true
	rewind = PvpRewind.new(CFG)
	HitQuery.rewind = rewind
	victim = auto_free(Body.new(HOST_SLOT, "rouge", HitQuery.LAYER_HERO))
	guest = auto_free(Body.new(GUEST_SLOT, "bleu", HitQuery.LAYER_HERO))
	mate = auto_free(Body.new(MATE_SLOT, "bleu", HitQuery.LAYER_HERO))
	monster = auto_free(Body.new(0, "", HitQuery.LAYER_ENEMY))
	monster.hero_id = ""
	server = auto_free(FakeServer.new())
	server.add_to_group(&"match_server")
	for b: Node in [victim, guest, mate, monster, server]:
		add_child(b)
	guest.global_position = Vector3(0.0, 0.0, 20.0)
	mate.global_position = Vector3(0.0, 0.0, -20.0)
	monster.global_position = Vector3(-20.0, 0.0, 0.0)
	world = victim.get_world_3d()
	rewind.call("set_rtt", GUEST_SLOT, RTT_MS)
	track = []


func after_test() -> void:
	HitQuery.rewind = null
	HitQuery.pvp_active = false
	PvpHeroCombat.reset_match_state()


## Ordre réel d'un tick de l'hôte, TICKS fois : la session note la fin du tick précédent (`record(tick − 1)`), puis la
## cible fait son pas du tick. À la fin, la simulation en est au tick TICKS et la cible a DÉJÀ bougé à ce tick (elle
## passe avant l'attaquant) : `track[TICKS]` est sa position présente. `closes_at` : dernier tick de duel ouvert.
func _run_victim(step_m := STEP_M, closes_at := 1000000, opens_at := 0) -> void:
	track = [Vector3.ZERO]
	victim.global_position = Vector3.ZERO
	for tick in range(1, TICKS + 1):
		rewind.call("record", tick - 1, [victim, guest, mate], tick - 1 >= opens_at and tick - 1 <= closes_at)
		victim.global_position = Vector3(step_m * tick, 0.0, 0.0)
		track.append(victim.global_position)
	server.tick = TICKS
	await get_tree().physics_frame
	await get_tree().physics_frame


## Coup direct de `attacker` (mêlée) visé en `at`.
func _strike(at: Vector3, attacker: Body) -> Array[Node3D]:
	HitQuery.direct(attacker)
	return HitQuery.sphere(world, at + CHEST, AIM_RADIUS, HitQuery.LAYER_ENEMY, [attacker])


## Requête d'un projectile ou d'un effet différé de `owner` : aucune annonce de coup direct.
func _indirect(at: Vector3, owner: Body) -> Array[Node3D]:
	return HitQuery.sphere(world, at + CHEST, AIM_RADIUS, HitQuery.LAYER_ENEMY, [owner])


func _count(key: String) -> int:
	return int((rewind.get("counters") as Dictionary)[key])


func test_rewind_is_full_rtt_plus_interpolation_plus_input_buffer_capped() -> void:
	# 2 périodes d'instantané à 20 /s = 100 ms (les 66 ms demandés sont sous la règle) ; tampon 2 ticks = 33,3 ms
	assert_float(PvpRewind.interp_ms(CFG)).is_equal_approx(100.0, 0.001)
	assert_float(PvpRewind.interp_ms(CFG, 30)).is_equal_approx(2000.0 / 30.0, 0.001)
	assert_float(PvpRewind.interp_ms(CFG, 15)).is_equal_approx(2000.0 / 15.0, 0.001)
	assert_float(PvpRewind.rewind_ms(0.0, CFG)).is_equal_approx(133.333, 0.01)
	assert_float(PvpRewind.rewind_ms(10.0, CFG)).is_equal_approx(143.333, 0.01)
	assert_float(PvpRewind.rewind_ms(RTT_MS, CFG)).is_equal(150.0)
	assert_float(PvpRewind.rewind_ms(-40.0, CFG)).is_equal_approx(133.333, 0.01)
	assert_int(PvpRewind.ticks_for(RTT_MS, CFG)).is_equal(CAP_TICKS)
	# le plafond est atteint dès 16,7 ms d'aller-retour
	assert_float(PvpRewind.cap_rtt_ms(CFG)).is_equal_approx(16.667, 0.01)
	# le plafond est une donnée : 250 ms laissent passer les 233 ms d'un ping de 100 ms, pas ceux d'un ping de 400 ms
	var wide := CFG.duplicate()
	wide["pvp_rewind_max_ms"] = 250
	assert_float(PvpRewind.rewind_ms(RTT_MS, wide)).is_equal_approx(233.333, 0.01)
	assert_float(PvpRewind.rewind_ms(400.0, wide)).is_equal(250.0)


func test_ticks_never_round_above_the_cap() -> void:
	# 140 ms = 8,4 ticks : 8, jamais 9 ; 150 ms = 9 ticks exactement
	var cfg := {"pvp_interp_delay_ms": 100, "pvp_rewind_max_ms": 148, "prediction_buffer_target": 2.0, "snapshot_hz": 20}
	assert_int(PvpRewind.ticks_for(500.0, cfg)).is_equal(8)
	assert_int(PvpRewind.ticks_for(500.0, CFG)).is_equal(9)


func test_shifted_query_moves_by_the_distance_the_target_travelled() -> void:
	var xf := Transform3D(Basis(Vector3.UP, 0.5), Vector3(1.0, 2.0, 3.0))
	var out := PvpRewind.shifted(xf, Vector3(5.0, 0.0, 0.0), Vector3(4.1, 0.0, 0.0))
	assert_vector(out.origin).is_equal_approx(Vector3(1.9, 2.0, 3.0), Vector3.ONE * 0.0001)
	assert_bool(out.basis.is_equal_approx(xf.basis)).is_true()


func test_guest_direct_hit_reaches_the_past_position_inside_the_cap() -> void:
	await _run_victim()
	# Act : l'invité frappe là où il voyait la cible, 9 ticks (150 ms) plus tôt : à 0,9 m derrière elle
	var hit := _strike(track[TICKS - CAP_TICKS], guest)
	# Assert : touché, alors que la cible n'y est plus (0,9 m > rayon du corps + rayon du coup)
	assert_bool(hit.has(victim)).is_true()
	assert_int(_count("added")).is_equal(1)


func test_rewind_is_exactly_the_cap_with_the_real_tick_order() -> void:
	# La cible a déjà fait son pas du tick TICKS quand l'invité frappe : le recul relit la fin du tick TICKS − 9
	# (150 ms avant sa position présente), jamais TICKS − 10 (166,7 ms : le « tick de trop » du juge, P2-1)
	await _run_victim()
	_strike(track[TICKS - CAP_TICKS], guest)
	var last: Dictionary = rewind.get("last")
	assert_int(int(last["past_tick"])).is_equal(TICKS - CAP_TICKS)
	assert_vector(last["past"]).is_equal_approx(track[TICKS - CAP_TICKS], Vector3.ONE * 0.0001)
	assert_vector(last["current"]).is_equal_approx(track[TICKS], Vector3.ONE * 0.0001)
	assert_float((last["current"] as Vector3).distance_to(last["past"])).is_equal_approx(STEP_M * CAP_TICKS, 0.0001)


func test_guest_does_not_hit_beyond_the_cap() -> void:
	await _run_victim()
	# Act : il vise où elle était 18 ticks (300 ms) plus tôt : au-delà du plafond de 150 ms, corps et coup compris
	# (9 ticks de plus que le plafond = 0,9 m, plus que rayon du corps + rayon du coup = 0,6 m)
	var hit := _strike(track[TICKS - BEYOND_TICKS], guest)
	assert_bool(hit.has(victim)).is_false()


func test_guest_misses_where_the_target_is_now_but_was_not_yet_for_him() -> void:
	await _run_victim()
	var hit := _strike(track[TICKS], guest)
	assert_bool(hit.has(victim)).is_false()
	assert_int(_count("removed")).is_equal(1)


func test_homing_bolt_of_a_guest_hits_a_running_target_where_it_is_now() -> void:
	# Tête chercheuse (kit_bolts.gd) : le trait suit la position PRÉSENTE de la cible. Sa requête n'annonce aucun coup
	# direct : elle est jugée au présent, sinon le trait arriverait sur une cible qui court sans jamais la toucher.
	await _run_victim()
	var hit: Array[Node3D] = HitQuery.sweep(world, track[TICKS] + CHEST + Vector3(0.0, 0.0, 1.0), track[TICKS] + CHEST,
		AIM_RADIUS, HitQuery.LAYER_ENEMY, [guest])
	assert_bool(hit.has(victim)).is_true()
	assert_bool(_indirect(track[TICKS - CAP_TICKS], guest).has(victim)).is_false()
	assert_int(_count("rewound")).is_equal(0)


func test_second_breath_blast_of_a_guest_is_not_rewound() -> void:
	# Second souffle (hero_hurt.gd) : l'explosion part quand l'invité est frappé, à l'heure de l'hôte ; personne n'a
	# visé le passé. Disque autour de l'invité, sans annonce : jugé au présent.
	await _run_victim()
	guest.global_position = track[TICKS - CAP_TICKS] + Vector3(0.0, 0.0, 0.3)
	await get_tree().physics_frame
	var blast: Array[Node3D] = HitQuery.disc(world, guest.global_position, 0.5, HitQuery.LAYER_ENEMY, [guest])
	# la cible est à 0,9 m : hors du disque au présent, dedans 150 ms plus tôt
	assert_bool(blast.has(victim)).is_false()
	assert_int(_count("rewound")).is_equal(0)


func test_direct_announcement_covers_one_query_only() -> void:
	await _run_victim()
	assert_bool(_strike(track[TICKS - CAP_TICKS], guest).has(victim)).is_true()
	# la requête suivante du même héros, sans annonce, est jugée au présent
	assert_bool(_indirect(track[TICKS - CAP_TICKS], guest).has(victim)).is_false()
	assert_int(_count("rewound")).is_equal(1)


func test_attacker_is_never_guessed_from_the_exclude_list() -> void:
	# `exclude` contient l'invité (et même la cible d'abord) : sans annonce, rien n'est rembobiné ; avec l'annonce du
	# bot de l'hôte comme attaquant, rien non plus, même si l'invité est dans `exclude`
	await _run_victim()
	HitQuery.sphere(world, track[TICKS] + CHEST, AIM_RADIUS, HitQuery.LAYER_ENEMY, [monster, guest])
	HitQuery.direct(mate)
	HitQuery.sphere(world, track[TICKS] + CHEST, AIM_RADIUS, HitQuery.LAYER_ENEMY, [guest, mate])
	assert_int(_count("rewound")).is_equal(0)


func test_host_and_bots_are_judged_at_the_present() -> void:
	await _run_victim()
	# Un bot de l'hôte (aucun aller-retour mesuré) : rembobinage 0, même pour un coup direct
	assert_bool(_strike(track[TICKS], mate).has(victim)).is_true()
	assert_bool(_strike(track[TICKS - CAP_TICKS], mate).has(victim)).is_false()
	assert_int(_count("rewound")).is_equal(0)


func test_wider_cap_reaches_further_back() -> void:
	var wide := CFG.duplicate()
	wide["pvp_rewind_max_ms"] = 250
	rewind = PvpRewind.new(wide)
	HitQuery.rewind = rewind
	rewind.call("set_rtt", GUEST_SLOT, 400.0)   # plafonné à 250 ms = 15 ticks
	await _run_victim()
	assert_bool(_strike(track[TICKS - 15], guest).has(victim)).is_true()
	assert_bool(_strike(track[TICKS - 15 - CAP_TICKS], guest).has(victim)).is_false()


func test_teammates_and_monsters_are_never_rewound() -> void:
	# Arrange : le coéquipier et le monstre ont bougé eux aussi
	for tick in range(1, TICKS + 1):
		rewind.call("record", tick - 1, [victim, guest, mate])
		mate.global_position = Vector3(STEP_M * tick, 0.0, -20.0)
		monster.global_position = Vector3(-20.0 + STEP_M * tick, 0.0, 0.0)
	await get_tree().physics_frame
	await get_tree().physics_frame
	# Assert : touchés là où ils SONT, pas là où ils étaient
	assert_bool(_strike(mate.global_position, guest).has(mate)).is_true()
	assert_bool(_strike(mate.global_position - Vector3(STEP_M * CAP_TICKS, 0.0, 0.0), guest).has(mate)).is_false()
	assert_bool(_strike(monster.global_position, guest).has(monster)).is_true()
	assert_bool(_strike(monster.global_position - Vector3(STEP_M * CAP_TICKS, 0.0, 0.0), guest).has(monster)).is_false()


func test_no_body_is_moved_by_a_rewound_query() -> void:
	await _run_victim()
	var before := victim.global_position
	_strike(track[TICKS - CAP_TICKS], guest)
	assert_vector(victim.global_position).is_equal(before)


func test_without_rewind_the_query_is_the_plain_one() -> void:
	await _run_victim()
	HitQuery.rewind = null
	assert_bool(_strike(track[TICKS], guest).has(victim)).is_true()
	assert_bool(_strike(track[TICKS - CAP_TICKS], guest).has(victim)).is_false()


func test_guest_strike_aimed_before_the_breach_closed_still_counts() -> void:
	# La Brèche se ferme 6 ticks (100 ms) avant l'arrivée du coup : l'invité l'a porté, sur son écran, 150 ms plus tôt
	await _run_victim(STEP_M, TICKS - 6)
	PvpHeroCombat.duels_open = false
	var packet := Packet.new()
	packet.source = guest
	assert_bool(_strike(track[TICKS - CAP_TICKS], guest).has(victim)).is_true()
	assert_bool(PvpHeroCombat.is_duel(packet, victim)).is_true()
	# le bot de l'hôte, lui, est jugé au présent : fermé
	packet.source = mate
	_strike(track[TICKS], mate)
	assert_bool(PvpHeroCombat.is_duel(packet, victim)).is_false()
	# et le tick suivant, l'invité sans coup rembobiné retrouve la fenêtre présente
	server.tick = TICKS + 1
	packet.source = guest
	assert_bool(PvpHeroCombat.is_duel(packet, victim)).is_false()


func test_guest_strike_aimed_before_the_breach_opened_does_not_count() -> void:
	# Même fenêtre que l'hôte, décalée : ouverte depuis 6 ticks chez l'hôte, encore fermée sur l'écran de l'invité
	await _run_victim(STEP_M, 1000000, TICKS - 6)
	PvpHeroCombat.duels_open = true
	var packet := Packet.new()
	packet.source = guest
	_strike(track[TICKS - CAP_TICKS], guest)
	assert_bool(PvpHeroCombat.is_duel(packet, victim)).is_false()
	packet.source = mate
	assert_bool(PvpHeroCombat.is_duel(packet, victim)).is_true()
