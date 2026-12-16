extends GdUnitTestSuite
## Lot 1 « règles fiables » du Débordement (Story PVP-LOT1, GDD multijoueur-pvp.md D2, D5, CA-P13) : compteur
## d'envoyés vivants rendu à toute sortie d'un monstre envoyé, explosions des envoyés qui épargnent l'envoyeur, plafond
## d'ennemis PAR moitié, XP ÷ taille d'équipe, résultat par équipe gagnante lu pour le joueur de ce poste, garde-fou
## de fin de partie, Foreuse intouchable hors Brèche, états statiques remis à zéro.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const WaveSchedule := preload("res://src/gameplay/waves/wave_schedule.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")

## Envois ouverts (1:30), hors Brèche ; et en pleine 3e Brèche (8:30 à 9:15), coque d'ouverture passée.
const CLOCK_SENDS := 100.0
const CLOCK_BREACH := 520.0
const FAUCHEUR := {"type": "faucheur", "elite": false, "affix": ""}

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


func _sent(by: String) -> Array:
	return get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool: return str(e.get_meta("pvp_sent_by", "")) == by)


func _sent_alive(director: Node, target: String) -> int:
	return int(((director.get("state") as RefCounted).get("sent_alive") as Dictionary)[target])


## Envoie des Pétards de bleu chez rouge et attend qu'ils soient posés.
func _send_petards(director: Node) -> Array:
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 500.0
	var r: Dictionary = director.call("request_send", "bleu", "petards")
	assert_bool(bool(r["ok"])).is_true()
	for i in 120:
		if _sent("bleu").size() >= int(r["units"]):
			break
		await get_tree().physics_frame
	return _sent("bleu")


# Point 1 : mort par un héros, explosion seule (`_die(false)`) et retrait direct décomptent chacun une fois et une seule.
func test_every_exit_of_a_sent_monster_frees_its_place_once() -> void:
	var director: Node = await _start()
	var petards: Array = await _send_petards(director)
	var n := petards.size()
	assert_int(n).is_greater_equal(3)
	assert_int(_sent_alive(director, "rouge")).is_equal(n)
	for p: Node in petards:
		p.set_physics_process(false)   # ils ne bougent ni n'explosent d'eux-mêmes pendant l'essai
	(petards[0] as Node).call("_die", false)   # Pétard qui explose seul : aucun `Combat.killed`
	await _ticks(40)
	assert_int(_sent_alive(director, "rouge")).is_equal(n - 1)
	var red: Node3D = _team(director, "rouge")[0]
	Combat.hit(petards[1], 99999.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	assert_int(_sent_alive(director, "rouge")).is_equal(n - 2)
	await _ticks(40)   # sa sortie d'arbre ne décompte pas une 2e fois
	assert_int(_sent_alive(director, "rouge")).is_equal(n - 2)
	(petards[2] as Node).queue_free()   # retrait sans mort
	await _ticks(3)
	assert_int(_sent_alive(director, "rouge")).is_equal(n - 3)
	assert_array(catcher.errors).is_empty()


# Point 1 : un envoi payé et annoncé arrive même si la vague se termine avant la fin de son annonce.
func test_announced_send_survives_the_end_of_a_wave() -> void:
	var director: Node = await _start()
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 500.0
	var r: Dictionary = director.call("request_send", "bleu", "pack")
	director.get("wave_manager").call("_cancel_spawns")   # ce que fait `_end_wave`
	await _ticks(90)
	assert_int(_sent("bleu").size()).is_equal(int(r["units"]))
	assert_int(_sent_alive(director, "rouge")).is_equal(int(r["units"]))


# Point 1 : les Pétards du cadeau empoisonné rendent aussi leur place.
func test_gift_petards_free_their_places() -> void:
	var director: Node = await _start()
	director.call("_gift_petards", {"tier": 0, "target": "rouge", "sender": "bleu"}, Vector3(-14.0, 0.0, 0.0), 3)
	assert_int(_sent_alive(director, "rouge")).is_equal(3)
	await _ticks(90)
	var petards := _sent("bleu")
	assert_int(petards.size()).is_equal(3)
	for p: Node in petards:
		p.call("_die", false)
	await _ticks(40)
	assert_int(_sent_alive(director, "rouge")).is_equal(0)


# Point 2 (CA-P13) : l'explosion d'un Pétard envoyé par bleu blesse rouge, jamais un héros bleu (même en invasion).
func test_sent_petard_blast_spares_the_sending_team() -> void:
	var director: Node = await _start()
	var petards: Array = await _send_petards(director)
	var petard: Node3D = petards[0]
	for p: Node in petards:
		p.set_physics_process(false)
	var red: Node3D = _team(director, "rouge")[0]
	var blue: Node3D = _team(director, "bleu")[0]
	red.global_position = petard.global_position + Vector3(1.2, 0.0, 0.0)
	blue.global_position = petard.global_position + Vector3(-1.2, 0.0, 0.0)
	await _ticks(2)
	var hp_red := float(red.get("health"))
	var hp_blue := float(blue.get("health"))
	petard.call("_explode", petard.global_position, false)
	assert_float(float(red.get("health"))).is_less(hp_red)
	assert_float(float(blue.get("health"))).is_equal(hp_blue)


# Point 3 : plafond PAR moitié. La moitié pleine retient son jumeau ; l'autre reçoit le sien ; le boss commun du centre
# ne compte pour aucune moitié.
func test_alive_cap_is_per_half_and_a_full_half_does_not_block_the_other() -> void:
	var director: Node = await _start()
	var wm: Node = director.get("wave_manager")
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 500.0
	var r: Dictionary = director.call("request_send", "bleu", "pack")   # 4 arrivées annoncées chez rouge
	var mode_cfg: Dictionary = (wm.get("mode_cfg") as Dictionary).duplicate(true)
	mode_cfg["max_alive_per_half"] = int(r["units"])
	wm.set("mode_cfg", mode_cfg)
	assert_int(int(wm.call("max_alive_per_half"))).is_equal(int(r["units"]))
	assert_int(int(wm.call("versus_room", "rouge"))).is_equal(0)
	assert_int(int(wm.call("versus_room", "bleu"))).is_equal(int(r["units"]))
	var centre := Node3D.new()
	centre.add_to_group("enemy")
	centre.set_meta("pvp_zone", "centre")
	arena.add_child(centre)
	assert_int(int(wm.call("versus_room", "bleu"))).is_equal(int(r["units"]))
	var announced_before := (wm.get("_announced") as Array).size()
	wm.call("_spawn_mirrored_capped", FAUCHEUR.duplicate(), Vector3(-12.0, 0.0, 6.0))
	assert_int((wm.get("_announced") as Array).size()).is_equal(announced_before + 1)   # le jumeau bleu sort
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(1)                 # le rouge attend
	assert_int(int(wm.call("versus_backlog_size", "bleu"))).is_equal(0)
	# une place se libère chez rouge : le monstre retenu sort
	mode_cfg["max_alive_per_half"] = int(r["units"]) + 1
	wm.call("_drain_versus_backlog")
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(0)
	centre.queue_free()


# Point 3, par la vraie boucle d'apparition (`_process_spawning`, places calculées par moitié) : la moitié pleine
# retient son jumeau, l'autre reçoit le sien ; dès qu'une place se libère, le monstre retenu est annoncé chez elle.
func test_spawning_loop_holds_the_full_half_then_announces_the_held_monster() -> void:
	var director: Node = await _start()
	var wm: Node = director.get("wave_manager")
	wm.set_physics_process(false)   # la boucle n'avance que par les appels de l'essai
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 500.0
	var r: Dictionary = director.call("request_send", "bleu", "pack")   # arrivées annoncées chez rouge
	var units := int(r["units"])
	var mode_cfg: Dictionary = (wm.get("mode_cfg") as Dictionary).duplicate(true)
	mode_cfg["max_alive_per_half"] = units
	wm.set("mode_cfg", mode_cfg)
	var queue: Array = wm.get("_queue")
	queue.clear()
	queue.append(FAUCHEUR.duplicate())
	wm.set("_group_timer", 0.0)
	var zone_count := func(zone: String) -> int:
		return (wm.get("_announced") as Array).filter(func(a: Dictionary) -> bool:
			var e: Dictionary = a["entry"]
			return str(e.get("_zone", "")) == zone and not e.has("_sent_by")).size()
	wm.call("_process_spawning", 0.1)
	assert_int(queue.size()).is_equal(0)                                   # la file commune a avancé
	assert_int(int(zone_count.call("bleu"))).is_equal(1)                   # le jumeau bleu est annoncé
	assert_int(int(zone_count.call("rouge"))).is_equal(0)                  # le rouge attend : sa moitié est pleine
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(1)
	wm.call("_process_spawning", 0.1)                                      # toujours pleine : il attend toujours
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(1)
	mode_cfg["max_alive_per_half"] = units + 1                             # une place se libère chez rouge
	wm.call("_process_spawning", 0.1)
	assert_int(int(wm.call("versus_backlog_size", "rouge"))).is_equal(0)
	assert_int(int(zone_count.call("rouge"))).is_equal(1)                  # le monstre retenu est annoncé chez rouge
	assert_int(int(zone_count.call("bleu"))).is_equal(1)                   # sans doublon chez bleu
	assert_int(int(wm.call("versus_room", "rouge"))).is_equal(0)


# Point 4 : gemmes ÷ M(N) avec N = taille de l'équipe (2), pas le nombre total de héros (4).
func test_monster_xp_is_scaled_by_team_size() -> void:
	var director: Node = await _start()
	var wm: Node = director.get("wave_manager")
	assert_int((director.get("server").call("heroes") as Array).size()).is_equal(4)
	var seen: Array = []
	wm.connect("enemy_spawned", func(e: Node) -> void: seen.append(e))
	var entry := FAUCHEUR.duplicate()
	entry["_zone"] = "rouge"
	wm.call("_spawn_enemy", entry, Vector3(-12.0, 0.0, 6.0))
	assert_int(seen.size()).is_equal(1)
	var cfg: Dictionary = wm.get("cfg")
	var tier := XpMath.value_tier(float(wm.get("elapsed")) / 60.0, GameData.get_domain("progression"))
	assert_float(float((seen[0] as Node).get("xp_scale"))).is_equal_approx(WaveSchedule.xp_scale(tier, 2, cfg), 0.0001)
	assert_float(WaveSchedule.xp_scale(tier, 2, cfg)).is_not_equal(WaveSchedule.xp_scale(tier, 4, cfg))


# Point 5 : le serveur garde et annonce l'équipe gagnante ; une victoire de PvP n'est pas un boss final tué.
func test_pvp_win_names_the_winning_team_and_is_not_a_final_boss_kill() -> void:
	var director: Node = await _start()
	var server: Node = director.get("server")
	var heard: Array = []
	server.connect("pvp_decided", func(w: String, why: String) -> void: heard.append([w, why]))
	director.call("_finish", "rouge", "foreuse")   # le joueur de ce poste est rouge (emplacement 1)
	assert_array(heard).is_equal([["rouge", "foreuse"]])
	assert_str(str(server.get("pvp_winner"))).is_equal("rouge")
	assert_str(str(server.get("result"))).is_equal("won")
	assert_bool(bool(server.get("_final_boss_dead"))).is_false()


# Point 5 : victoire, défaite et Brouillard se décident pour l'équipe du joueur local de CE poste, même si le
# directeur a gardé une autre équipe par défaut.
func test_result_and_fog_follow_the_local_player_team_of_this_station() -> void:
	var director: Node = await _start()
	var server: Node = director.get("server")
	for h: Node in server.call("heroes"):
		h.set("is_local", false)
	(_team(director, "bleu")[0] as Node).set("is_local", true)   # ce poste joue un héros bleu
	assert_str(str(director.call("local_team_now"))).is_equal("bleu")
	var nights := get_tree().get_nodes_in_group("neon_night")
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["rouge"] = 200.0
	assert_bool(bool(director.call("request_send", "rouge", "curse_fog")["ok"])).is_true()
	assert_bool(bool(nights[0].get("active"))).is_true()
	director.call("_finish", "bleu", "foreuse")
	assert_str(str(server.get("pvp_winner"))).is_equal("bleu")
	assert_str(str(server.get("result"))).is_equal("won")


func test_draw_is_a_loss_named_draw() -> void:
	var director: Node = await _start()
	var server: Node = director.get("server")
	director.call("_finish", "", "timeout")
	assert_str(str(server.get("result"))).is_equal("lost")
	assert_str(str(server.get("defeat_reason"))).is_equal("draw")
	assert_str(str(server.get("pvp_winner"))).is_equal("")


# Point 6 : au chronomètre final, une Foreuse absente compte pour 0 PV, sans erreur.
func test_timeout_without_a_foreuse_does_not_crash() -> void:
	var director: Node = await _start()
	(director.get("layout_node").get("foreuses") as Dictionary).erase("bleu")
	director.call("_check_end", 99999.0)
	assert_bool(bool(director.get("finished"))).is_true()
	assert_str(str(director.get("winner"))).is_equal("rouge")
	assert_array(catcher.errors).is_empty()


# Point 9 : hors Brèche, un coup de héros adverse ne retire rien à la Foreuse ; Brèches ouvertes, il compte.
func test_foreuse_ignores_enemy_hero_hits_outside_a_breach() -> void:
	var director: Node = await _start(400.0)   # entre deux Brèches, coque d'ouverture passée
	var f: Node3D = director.call("foreuse", "bleu")
	var red: Node3D = _team(director, "rouge")[0]
	for h: Node3D in _team(director, "bleu"):
		h.global_position = Vector3(20.0, 0.1, 20.0)
	await _ticks(2)
	assert_bool(bool(director.call("breach_open"))).is_false()
	var hp := float(f.get("health"))
	Combat.hit(f, 500.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	assert_float(float(f.get("health"))).is_equal(hp)


# Point 9, cas positif : Brèches ouvertes, le coup d'un héros adverse compte sur la Foreuse (F-P10 : `hero_hit_loss`
# sans défenseur près d'elle) ; un coup de son propre camp ne compte jamais.
func test_foreuse_takes_enemy_hero_hits_while_a_breach_is_open() -> void:
	var director: Node = await _start(CLOCK_BREACH)
	var f: Node3D = director.call("foreuse", "bleu")
	var red: Node3D = _team(director, "rouge")[0]
	for h: Node3D in _team(director, "bleu"):
		h.global_position = Vector3(20.0, 0.1, 20.0)   # aucun défenseur près de la Foreuse
	await _ticks(3)
	assert_bool(bool(director.call("breach_open"))).is_true()
	var hp := float(f.get("health"))
	Combat.hit(f, 500.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	assert_float(float(f.get("health"))).is_equal_approx(hp - Rules.hero_hit_loss(false, director.get("deb")), 0.0001)
	var blue: Node3D = _team(director, "bleu")[0]
	hp = float(f.get("health"))
	Combat.hit(f, 500.0, blue.global_position, 0.0, {"source": blue, "team": "hero"})
	assert_float(float(f.get("health"))).is_equal(hp)


# Point 8 : une partie qui commence ne garde aucun état statique de PvP de la précédente ; la sortie les remet aussi.
func test_static_pvp_flags_do_not_leak_between_matches() -> void:
	HitQuery.pvp_active = true      # fuite simulée d'une partie de PvP précédente
	PvpHeroCombat.duels_open = false
	var pve := (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(pve)
	await _ticks(3)
	assert_bool(HitQuery.pvp_active).is_false()
	assert_bool(PvpHeroCombat.duels_open).is_true()
	pve.queue_free()
	await _ticks(2)
	var director: Node = await _start()
	assert_bool(HitQuery.pvp_active).is_true()
	assert_bool(PvpHeroCombat.duels_open).is_false()   # hors Brèche
	assert_bool(is_instance_valid(director)).is_true()
	arena.queue_free()
	await _ticks(2)
	assert_bool(HitQuery.pvp_active).is_false()
	assert_bool(PvpHeroCombat.duels_open).is_true()
