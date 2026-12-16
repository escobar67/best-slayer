extends GdUnitTestSuite
## Lot 2 du Débordement (Story PVP-LOT2, GDD multijoueur-pvp.md D2, D5, CA-P13, CA-P17, F-P13) dans la vraie arène :
## vague propre malgré un Pétard de vague qui explose seul, envoi refusé quand la moitié adverse est pleine, deux
## Foreuses à 0 au même tick = nul, réapparition raccourcie en Brèche, récompense partielle du boss commun, file
## retenue gardée d'une vague à l'autre, Pétard envoyé tué pendant sa mèche.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")

## Envois ouverts (1:30), hors Brèche ; entre deux Brèches, coque passée ; en pleine 3e Brèche (8:30 à 9:15).
const CLOCK_SENDS := 100.0
const CLOCK_CLOSED := 400.0
const CLOCK_BREACH := 520.0
const FAUCHEUR := {"type": "faucheur", "elite": false, "affix": ""}
const PETARD := {"type": "petard", "elite": false, "affix": ""}
const RICH := 500.0

var arena: Node
var fixture: RefCounted
var catcher: Fixture.ErrorCatcher


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")
	catcher = Fixture.ErrorCatcher.new()
	OS.add_logger(catcher)


func after_test() -> void:
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	PvpHeroCombat.reset_match_state()


func _start(offset := CLOCK_SENDS) -> Node:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", offset)
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	var director: Node = arena.get_node("DebordementDirector")
	director.set("auto_send_teams", [] as Array[String])
	return director


func _ticks(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func _team(director: Node, team: String) -> Array:
	return (director.get("server").call("heroes") as Array).filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == team)


func _bank(director: Node) -> Dictionary:
	return (director.get("state") as RefCounted).get("rancune")


func _spawn_native(wm: Node, entry: Dictionary, zone: String, pos: Vector3) -> Node:
	var seen: Array = []
	var catch := func(e: Node) -> void: seen.append(e)
	wm.connect("enemy_spawned", catch)
	var e := entry.duplicate()
	e["_zone"] = zone
	wm.call("_spawn_enemy", e, pos)
	wm.disconnect("enemy_spawned", catch)
	return seen[0]


func _set_cap(wm: Node, cap: int) -> void:
	var mode_cfg: Dictionary = (wm.get("mode_cfg") as Dictionary).duplicate(true)
	mode_cfg["max_alive_per_half"] = cap
	wm.set("mode_cfg", mode_cfg)


# 3a : un Pétard de vague qui explose seul (aucun `Combat.killed`) n'empêche plus le bonus de vague propre.
func test_a_wave_petard_that_blows_up_alone_does_not_block_the_clean_wave_bonus() -> void:
	var director: Node = await _start()
	var wm: Node = director.get("wave_manager")
	wm.set_physics_process(false)   # la vague ne bouge plus : seuls les deux monstres de l'essai comptent
	(wm.get("_queue") as Array).clear()
	var w := int(wm.get("current_wave"))
	var faucheur: Node = _spawn_native(wm, FAUCHEUR, "rouge", Vector3(-12.0, 0.0, 6.0))
	var petard: Node = _spawn_native(wm, PETARD, "rouge", Vector3(-12.0, 0.0, -6.0))
	faucheur.set_physics_process(false)
	petard.set_physics_process(false)
	var track: Dictionary = (director.get("_wave_track") as Dictionary)["rouge:%d" % w]
	assert_int(int(track["alive"])).is_equal(2)
	var red: Node3D = _team(director, "rouge")[0]
	Combat.hit(faucheur, 99999.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	assert_int(int(track["alive"])).is_equal(1)
	var before := float(_bank(director)["rouge"])
	assert_float(before).is_greater(0.0)
	petard.call("_die", false)   # explose seul : pas de tueur, pas de Rancune de kill
	await _ticks(60)
	assert_int(int(track["alive"])).is_equal(0)
	assert_bool(bool(track["done"])).is_true()
	assert_float(float(_bank(director)["rouge"])).is_greater(before)   # bonus de vague propre versé
	await _ticks(40)   # la sortie d'arbre du Faucheur tué ne décompte pas une 2e fois
	assert_int(int(track["alive"])).is_equal(0)
	assert_array(catcher.errors).is_empty()


# 3b, CA-P17 : moitié adverse pleine → refus « full » au menu et à l'achat, Rancune gardée, rien d'annoncé.
func test_a_send_to_a_full_half_is_refused_and_the_rancune_stays() -> void:
	var director: Node = await _start()
	var wm: Node = director.get("wave_manager")
	wm.set_physics_process(false)
	_bank(director)["bleu"] = RICH
	_set_cap(wm, 2)   # 2 places chez rouge : la Meute (4) ne tient pas
	assert_int(int(wm.call("versus_room", "rouge"))).is_equal(2)
	var pack: Dictionary = (director.call("menu_entries", "bleu") as Array).filter(
		func(e: Dictionary) -> bool: return str(e["kind"]) == "pack")[0]
	assert_bool(bool(pack["ok"])).is_false()
	assert_str(str(pack["reason"])).is_equal("full")
	var announced := (wm.get("_announced") as Array).size()
	var r: Dictionary = director.call("request_send", "bleu", "pack")
	assert_bool(bool(r["ok"])).is_false()
	assert_str(str(r["reason"])).is_equal("full")
	assert_float(float(_bank(director)["bleu"])).is_equal(RICH)
	assert_int((wm.get("_announced") as Array).size()).is_equal(announced)
	assert_int(int(((director.get("state") as RefCounted).get("sent_alive") as Dictionary)["rouge"])).is_equal(0)
	# une malédiction ne pose aucun monstre : elle part quand même
	assert_bool(bool(director.call("request_send", "bleu", "curse_fog")["ok"])).is_true()
	# de la place : le même envoi part (la recharge d'équipe ne vient que d'un envoi réussi)
	_set_cap(wm, 30)
	director.set("_last_send", {"rouge": -INF, "bleu": -INF})
	var ok: Dictionary = director.call("request_send", "bleu", "pack")
	assert_bool(bool(ok["ok"])).is_true()
	assert_float(float(_bank(director)["bleu"])).is_less(RICH)


# CA-P17 : les Pétards du cadeau empoisonné respectent aussi le plafond de la moitié.
func test_gift_petards_respect_the_half_cap() -> void:
	var director: Node = await _start()
	var wm: Node = director.get("wave_manager")
	wm.set_physics_process(false)
	_set_cap(wm, 1)
	director.call("_gift_petards", {"tier": 0, "target": "rouge", "sender": "bleu"}, Vector3(-14.0, 0.0, 0.0), 3)
	assert_int(int(((director.get("state") as RefCounted).get("sent_alive") as Dictionary)["rouge"])).is_equal(1)
	assert_int((wm.get("_announced") as Array).size()).is_equal(1)


# Deux Foreuses à 0 au même tick : nul (avant, rouge était traitée en premier et bleu gagnait toujours).
func test_both_drills_falling_in_the_same_tick_is_a_draw() -> void:
	var director: Node = await _start(CLOCK_CLOSED)
	var t := float(director.call("clock"))
	for team: String in Rules.TEAMS:
		var f: Node = director.call("foreuse", team)
		f.call("lose", float(f.get("max_health")) * 2.0, t)
	await _ticks(2)
	assert_bool(bool(director.get("finished"))).is_true()
	assert_str(str(director.get("winner"))).is_equal("")
	assert_str(str(director.get("server").get("defeat_reason"))).is_equal("draw")


func test_a_single_fallen_drill_still_loses() -> void:
	var director: Node = await _start(CLOCK_CLOSED)
	var f: Node = director.call("foreuse", "bleu")
	f.call("lose", float(f.get("max_health")) * 2.0, float(director.call("clock")))
	await _ticks(2)
	assert_bool(bool(director.get("finished"))).is_true()
	assert_str(str(director.get("winner"))).is_equal("rouge")


# F-P13 : une mort pendant une Brèche ouverte attend `breaches.respawn_mult` × le délai normal ; hors Brèche, le délai normal.
func test_respawn_is_shorter_while_a_breach_is_open() -> void:
	var director: Node = await _start(CLOCK_BREACH)
	await _ticks(3)
	var server: Node = director.get("server")
	var deb: Dictionary = director.get("deb")
	var mult := float((deb["breaches"] as Dictionary)["respawn_mult"])
	assert_bool(bool(director.call("breach_open"))).is_true()
	assert_float(float(server.get("pvp_respawn_mult"))).is_equal_approx(mult, 0.0001)
	var hero: Node = _team(director, "rouge")[0]
	var p: Dictionary = (server.get("cfg") as Dictionary).get("pvp_respawn", {})
	var plain := MatchMath.pvp_respawn_seconds(int(hero.get("level")), float(server.call("pace_clock")) / 60.0,
		float(p["base"]), float(p["per_level"]), float(p["per_minute"]), float(p["max"]))
	assert_float(float(server.call("respawn_seconds", hero))).is_equal_approx(plain * mult, 0.05)
	assert_float(mult).is_less(1.0)


func test_respawn_is_normal_outside_a_breach() -> void:
	var director: Node = await _start(CLOCK_CLOSED)
	await _ticks(3)
	assert_bool(bool(director.call("breach_open"))).is_false()
	assert_float(float(director.get("server").get("pvp_respawn_mult"))).is_equal(1.0)


# Boss commun retiré sans être tué : chaque équipe touche sa part de Rancune au prorata de ses dégâts.
func test_centre_boss_withdrawal_pays_each_team_its_damage_share() -> void:
	var director: Node = await _start(CLOCK_CLOSED)
	var cb: Node = director.get("centre_boss")
	var boss_hp := 10000.0
	cb.set("damage", {"rouge": 6000.0, "bleu": 1000.0})
	var heard: Array = []
	cb.connect("partial_rewarded", func(paid: Dictionary) -> void: heard.append(paid))
	var before: Dictionary = _bank(director).duplicate()
	cb.call("_pay_partial", boss_hp)
	var gain_r := float(_bank(director)["rouge"]) - float(before["rouge"])
	var gain_b := float(_bank(director)["bleu"]) - float(before["bleu"])
	assert_float(gain_r).is_greater(0.0)
	assert_float(gain_r).is_equal_approx(gain_b * 6.0, 0.001)
	assert_int(heard.size()).is_equal(1)
	# personne n'a touché le boss : rien
	cb.set("damage", {"rouge": 0.0, "bleu": 0.0})
	cb.call("_pay_partial", boss_hp)
	assert_int(heard.size()).is_equal(1)


# File retenue d'une moitié pleine : gardée à la fin de la vague (les deux équipes reçoivent les mêmes vagues), sortie
# à au moins `spawn_min_distance` m des héros de la moitié, et son annonce survit elle aussi à une fin de vague.
func test_held_monsters_survive_the_end_of_a_wave_and_come_out_away_from_heroes() -> void:
	var director: Node = await _start()
	var wm: Node = director.get("wave_manager")
	wm.set_physics_process(false)
	_set_cap(wm, 0)
	var held_at := Vector3(-12.0, 0.0, 6.0)
	wm.call("_spawn_mirrored_capped", FAUCHEUR.duplicate(), held_at)
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(1)
	assert_int(int(wm.call("versus_backlog_size", "bleu"))).is_equal(1)
	wm.call("_cancel_spawns")   # ce que fait `_end_wave`
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(1)
	assert_int(int(wm.call("versus_backlog_size", "bleu"))).is_equal(1)
	# un héros rouge s'est mis là où le monstre devait sortir
	var red: Node3D = _team(director, "rouge")[0]
	var planned: Vector3 = ((wm.get("_versus_backlog") as Dictionary)["rouge"] as Array)[0]["pos"]
	red.global_position = Vector3(planned.x, red.global_position.y, planned.z)
	_set_cap(wm, 30)
	wm.call("_drain_versus_backlog")
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(0)
	var out: Array = (wm.get("_announced") as Array).filter(func(a: Dictionary) -> bool:
		return str((a["entry"] as Dictionary).get("_zone", "")) == "rouge")
	assert_int(out.size()).is_equal(1)
	var min_d := float((wm.get("cfg") as Dictionary)["spawn_min_distance"])
	assert_float(SpawnPlacer.flat_distance(out[0]["pos"], red.global_position)).is_greater_equal(min_d - 0.01)
	assert_str(Rules.zone_of(out[0]["pos"], director.get("layout"))).is_equal("rouge")
	wm.call("_cancel_spawns")   # la vague finit pendant l'annonce : le monstre retenu arrive quand même
	assert_int((wm.get("_announced") as Array).filter(func(a: Dictionary) -> bool:
		return not (a["entry"] as Dictionary).has("_sent_by")).size()).is_equal(2)
	# fin de partie : tout est annulé
	director.call("_finish", "rouge", "foreuse")
	_set_cap(wm, 0)
	wm.call("_spawn_mirrored_capped", FAUCHEUR.duplicate(), held_at)
	wm.call("_cancel_spawns")
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(0)


# CA-P13 : un Pétard envoyé par bleu, tué pendant sa mèche par un héros rouge (explosion créditée à ce héros), blesse
# quand même l'équipe visée (rouge) et n'épargne que l'équipe qui l'a envoyé, même Brèches ouvertes.
func test_sent_petard_killed_during_its_fuse_by_the_target_team_only_spares_the_senders() -> void:
	var director: Node = await _start(CLOCK_BREACH)
	await _ticks(3)
	assert_bool(bool(director.call("breach_open"))).is_true()
	_bank(director)["bleu"] = RICH
	var r: Dictionary = director.call("request_send", "bleu", "petards")
	assert_bool(bool(r["ok"])).is_true()
	var petards: Array = []
	for i in 120:
		petards = get_tree().get_nodes_in_group("enemy").filter(
			func(e: Node) -> bool: return str(e.get_meta("pvp_sent_by", "")) == "bleu")
		if petards.size() >= int(r["units"]):
			break
		await get_tree().physics_frame
	for p: Node in petards:
		p.set_physics_process(false)
	var petard: Node3D = petards[0]
	for p: Node3D in petards.slice(1):
		p.global_position = petard.global_position + Vector3(0.0, 0.0, 40.0)   # hors du rayon : une seule explosion
	var reds: Array = _team(director, "rouge")
	var blue: Node3D = _team(director, "bleu")[0]
	(reds[0] as Node3D).global_position = petard.global_position + Vector3(1.2, 0.0, 0.0)
	(reds[1] as Node3D).global_position = petard.global_position + Vector3(0.0, 0.0, 1.2)
	blue.global_position = petard.global_position + Vector3(-1.2, 0.0, 0.0)
	for h: Node in reds + [blue]:
		h.set_physics_process(false)
	await _ticks(2)
	var hp_killer := float(reds[0].get("health"))
	var hp_mate := float(reds[1].get("health"))
	var hp_blue := float(blue.get("health"))
	petard.set("_fuse_lit", true)   # mèche allumée : sa mort déclenche l'explosion, créditée à son tueur
	Combat.hit(petard, 99999.0, (reds[0] as Node3D).global_position, 0.0, {"source": reds[0], "team": "hero"})
	await _ticks(4)
	assert_float(float(reds[0].get("health"))).is_less(hp_killer)
	assert_float(float(reds[1].get("health"))).is_less(hp_mate)
	assert_float(float(blue.get("health"))).is_equal(hp_blue)
