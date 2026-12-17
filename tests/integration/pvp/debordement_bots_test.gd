extends GdUnitTestSuite
## Bots du Débordement en arène (plan PvP lot 7 ; rapport du juge du 2026-12-16 : « Bots : tournent en rond ; ne visent,
## n'envahissent, ne défendent pas ») : un bot tue un monstre posé près de sa Foreuse par ses propres attaques, les bots
## restent dans leur moitié hors Brèche, une seule sentinelle par équipe de bots, l'IA d'envoi garde sa réserve.
## Passe 2 (juge du lot 7) : l'envahisseur change vraiment de moitié et inflige un dégât, puis rentre à la fermeture ;
## repli sous le seuil de PV ; mort en invasion → but remis à « défendre » ; un bot de mêlée blesse le boss commun ;
## fin de partie ; cadence de réflexion tenue sans cible.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const Brain := preload("res://src/gameplay/pvp/pvp_bot_brain.gd")
const Pilot := preload("res://src/gameplay/pvp/pvp_bot_pilot.gd")
const GameData := preload("res://src/core/game_data.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## Horloge hors Brèche, envois ouverts (1:40) ; et en pleine 3e Brèche (8:30 à 9:15).
const CLOCK_CALM := 100.0
const CLOCK_BREACH := 520.0
## 3e Brèche à peine ouverte (8:30 → 9:15) : toute la fenêtre pour traverser et frapper.
const CLOCK_BREACH_START := 512.0
const BREACH_CLOSES := 555.0
## 2 s avant la Brèche de 11:30 qui fait sortir le boss commun.
const CLOCK_BOSS := 688.0
## Bornes d'attente (ticks) : traversée d'une Brèche, réapparition, combat du boss.
const CROSS_TICKS := 1500
const RESPAWN_TICKS := 1800
const BOSS_TICKS := 2600
## Part de PV posée au bot pour déclencher le repli (sous `retreat.hp`).
const LOW_HP := 0.2
## Le repli est tenu pour réel si le bot s'est rapproché de chez lui d'au moins cette distance (m).
const RETREAT_PROGRESS := 5.0
## Monstre posé à cette distance (m) de la Foreuse bleue, vers le mur.
const MONSTER_FROM_DRILL := 7.0
## Temps laissé à un bot pour rejoindre et tuer un Faucheur (ticks : 20 s).
const KILL_TICKS := 1200
## Durée d'observation des déplacements (ticks : 10 s).
const WATCH_TICKS := 600
## Écart toléré (degrés) entre l'avant du bot et le monstre au moment du coup fatal.
const AIM_TOLERANCE_DEG := 30.0
const FAUCHEUR := {"type": "faucheur", "elite": false, "affix": ""}

var arena: Node
var fixture: RefCounted
var catcher: Fixture.ErrorCatcher
var _kills: Array = []
## Coups portés : [cible, source, dégâts].
var _hits: Array = []


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")
	catcher = Fixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	_kills = []
	_hits = []
	Combat.events().killed.connect(_on_killed)
	Combat.events().damage_taken.connect(_on_damage)


func after_test() -> void:
	Combat.events().killed.disconnect(_on_killed)
	Combat.events().damage_taken.disconnect(_on_damage)
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	PvpHeroCombat.reset_match_state()


## Note chaque mort : [victime, tueur, cible du pilote du tueur à cet instant, écart (degrés) entre l'avant du tueur et
## la victime]. Un bot qui tourne en rond tue parfois par hasard : il n'a ni cible ni visée.
func _on_killed(victim: Object, killer: Object) -> void:
	var aimed: Object = null
	var off_deg := 180.0
	if killer is Node3D and (killer as Node).has_node("BotDriver") and victim is Node3D:
		var pilot: RefCounted = _pilot(killer as Node)
		aimed = pilot.get("target") if pilot != null else null
		var pivot := (killer as Node).get_node_or_null("CameraPivot") as Node3D
		var to := (victim as Node3D).global_position - (killer as Node3D).global_position
		to.y = 0.0
		if pivot != null and to.length() > 0.01:
			off_deg = rad_to_deg(Vector3.FORWARD.rotated(Vector3.UP, pivot.rotation.y).angle_to(to))
	_kills.append([victim, killer, aimed, off_deg])


func _on_damage(packet: RefCounted, target: Object) -> void:
	_hits.append([target, packet.get("source"), float(packet.get("final_damage"))])


## Vide la moitié `zone` de ses monstres (pression nulle : rien ne retient ni ne tue le bot observé).
func _clear_zone(zone: String) -> void:
	for e: Node in get_tree().get_nodes_in_group("enemy"):
		if str(e.get_meta("pvp_zone", "")) == zone and not e.is_queued_for_deletion():
			e.queue_free()


## Partie en pleine Brèche, sans envois : attend que le rôdeur bleu (2e bot) soit entré dans la moitié rouge.
## Renvoie [directeur, sentinelle, rôdeur] ; le rôdeur est null s'il n'a pas traversé à temps.
func _start_invasion() -> Array:
	var director: Node = await _start(CLOCK_BREACH_START)
	director.set("auto_send_teams", [] as Array[String])
	var layout: Dictionary = director.get("layout")
	var blue: Array = _bots(director, "bleu")
	var rover: Node3D = blue[1]
	for i in CROSS_TICKS:
		_clear_zone("bleu")
		_clear_zone("rouge")
		await get_tree().physics_frame
		if not bool(rover.get("_dead")) and Rules.zone_of(rover.global_position, layout) == "rouge":
			return [director, blue[0], rover]
	return [director, blue[0], null]


func _start(offset: float) -> Node:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", offset)
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	return arena.get_node("DebordementDirector")


func _bots(director: Node, team: String) -> Array:
	var list: Array = (director.get("server").call("heroes") as Array).filter(func(h: Node) -> bool:
		return str(h.get("pvp_team")) == team and h.has_node("BotDriver"))
	list.sort_custom(func(a: Node, b: Node) -> bool: return int(a.get("slot")) < int(b.get("slot")))
	return list


func _pilot(hero: Node) -> RefCounted:
	return hero.get_node("BotDriver").get("pvp_pilot")


func test_bot_kills_a_monster_near_its_drill_with_its_own_attacks() -> void:
	# Arrange : partie calme, pas d'envois ; un Faucheur posé devant la Foreuse bleue (équipe de deux bots)
	var director: Node = await _start(CLOCK_CALM)
	director.set("auto_send_teams", [] as Array[String])
	var layout: Dictionary = director.get("layout")
	var drill := Rules.foreuse_pos("bleu", layout)
	var entry := FAUCHEUR.duplicate()
	entry["_zone"] = "bleu"
	var before := get_tree().get_nodes_in_group("enemy")
	(director.get("wave_manager") as Node).call("spawn_pvp", entry, Vector3(drill.x - MONSTER_FROM_DRILL, 0.1, 0.0))
	var monster: Node = null
	for i in KILL_TICKS:
		await get_tree().physics_frame
		if monster == null:
			for e: Node in get_tree().get_nodes_in_group("enemy"):
				if not before.has(e) and str(e.get_meta("pvp_zone", "")) == "bleu" and str(e.get("enemy_id")) == "faucheur":
					monster = e
					break
		# Act : les bots jouent seuls ; on s'arrête dès que le Faucheur posé est mort
		if monster != null and _kills.any(func(k: Array) -> bool: return k[0] == monster):
			break
	# Assert : le Faucheur posé devant la Foreuse bleue est mort de la main d'un bot bleu
	assert_object(monster).is_not_null()
	var blue_kills := _kills.filter(func(k: Array) -> bool:
		return k[0] == monster and is_instance_valid(k[1]) and str((k[1] as Object).get("pvp_team")) == "bleu" \
			and (k[1] as Node).has_node("BotDriver"))
	assert_int(blue_kills.size()).is_equal(1)
	# … qui le visait : c'était la cible de son pilote, et il lui faisait face
	if blue_kills.size() == 1:
		assert_object(blue_kills[0][2]).is_same(monster)
		assert_float(float(blue_kills[0][3])).is_less(AIM_TOLERANCE_DEG)
	assert_array(catcher.errors).is_empty()


func test_bots_stay_in_their_half_outside_a_breach() -> void:
	# Arrange
	var director: Node = await _start(CLOCK_CALM)
	var layout: Dictionary = director.get("layout")
	var bots: Array = _bots(director, "bleu") + _bots(director, "rouge")
	assert_int(bots.size()).is_equal(3)
	# Act / Assert : à chaque tick, chaque bot vivant est dans sa moitié et poursuit un but de défense
	for i in WATCH_TICKS:
		await get_tree().physics_frame
		for h: Node3D in bots:
			if bool(h.get("_dead")):
				continue
			assert_str(Rules.zone_of(h.global_position, layout)).is_equal(str(h.get("pvp_team")))
			assert_str(str(_pilot(h).get("goal"))).is_equal(Brain.DEFEND)
	assert_bool(bool(director.call("breach_open"))).is_false()
	assert_array(catcher.errors).is_empty()


func test_rover_crosses_a_breach_hits_the_enemy_and_is_home_after_it_closes() -> void:
	# Arrange : Brèche à peine ouverte, moitiés tenues vides ; la sentinelle est le 1er bot bleu, le rôdeur le 2e
	var r: Array = await _start_invasion()
	var director: Node = r[0]
	var sentinel: Node3D = r[1]
	var rover: Node3D = r[2]
	var layout: Dictionary = director.get("layout")
	# Assert : le rôdeur a vraiment changé de moitié, en invasion
	assert_object(rover).is_not_null()
	if rover == null:
		return
	assert_str(str(_pilot(rover).get("goal"))).is_equal(Brain.INVADE)
	var drill_hits: Array = []
	(director.call("foreuse", "rouge") as Node).connect("hit_by_hero", func(_team: String, src: Node) -> void:
		drill_hits.append(src))
	# Act : jusqu'à la fermeture des Brèches + le délai de retour
	var grace := float((director.get("deb") as Dictionary)["breaches"]["return_grace_s"])
	while float(director.call("clock")) < BREACH_CLOSES + grace + 1.0:
		_clear_zone("bleu")
		_clear_zone("rouge")
		await get_tree().physics_frame
		# la sentinelle ne quitte jamais sa moitié
		if not bool(sentinel.get("_dead")):
			assert_str(Rules.zone_of(sentinel.global_position, layout)).is_equal("bleu")
			assert_str(str(_pilot(sentinel).get("goal"))).is_equal(Brain.DEFEND)
	# Assert : il a infligé un dégât chez l'adversaire (Foreuse rouge ou héros rouge)…
	var hero_hits := _hits.filter(func(h: Array) -> bool:
		return h[1] == rover and is_instance_valid(h[0]) and str((h[0] as Object).get("pvp_team")) == "rouge" and float(h[2]) > 0.0)
	assert_int(drill_hits.count(rover) + hero_hits.size()).is_greater(0)
	# … et, Brèches fermées, tous les bots sont chez eux et défendent
	assert_bool(bool(director.call("breach_open"))).is_false()
	for h: Node3D in _bots(director, "bleu") + _bots(director, "rouge"):
		if not bool(h.get("_dead")):
			assert_str(Rules.zone_of(h.global_position, layout)).is_equal(str(h.get("pvp_team")))
			assert_str(str(_pilot(h).get("goal"))).is_equal(Brain.DEFEND)
	assert_array(catcher.errors).is_empty()


func test_invading_bot_retreats_home_under_the_hp_threshold() -> void:
	# Arrange : rôdeur entré chez l'adversaire
	var r: Array = await _start_invasion()
	var director: Node = r[0]
	var rover: Node3D = r[2]
	var layout: Dictionary = director.get("layout")
	assert_object(rover).is_not_null()
	if rover == null:
		return
	var home := Rules.foreuse_pos("bleu", layout)
	var from := Brain.flat_distance(rover.global_position, home)
	var seen_retreat := false
	var closest := from
	var got_home := false
	# Act : PV tenus bas (sous `retreat.hp`) tant qu'il est loin de chez lui
	for i in CROSS_TICKS:
		if bool(rover.get("_dead")) or not bool(director.call("breach_open")):
			break
		rover.set("health", float(rover.get("max_health")) * LOW_HP)
		_clear_zone("bleu")
		_clear_zone("rouge")
		await get_tree().physics_frame
		seen_retreat = seen_retreat or str(_pilot(rover).get("goal")) == Brain.RETREAT
		closest = minf(closest, Brain.flat_distance(rover.global_position, home))
		if Rules.zone_of(rover.global_position, layout) == "bleu":
			got_home = true
			break
	# Assert : but de repli pris, et chemin du retour réellement parcouru (rentré, ou nettement rapproché avant de mourir)
	assert_float(LOW_HP).is_less(float((director.get("deb") as Dictionary)["bots"]["retreat"]["hp"]))
	assert_bool(seen_retreat).is_true()
	assert_bool(got_home or from - closest >= RETREAT_PROGRESS).is_true()
	if got_home and not bool(rover.get("_dead")):
		# rentré blessé : il défend, il ne repart pas
		for i in 30:
			rover.set("health", float(rover.get("max_health")) * LOW_HP)
			await get_tree().physics_frame
			assert_str(str(_pilot(rover).get("goal"))).is_not_equal(Brain.INVADE)
	assert_array(catcher.errors).is_empty()


func test_bot_killed_while_invading_starts_over_from_defense() -> void:
	# Arrange : rôdeur en invasion chez l'adversaire
	var r: Array = await _start_invasion()
	var director: Node = r[0]
	var rover: Node3D = r[2]
	assert_object(rover).is_not_null()
	if rover == null:
		return
	assert_str(str(_pilot(rover).get("goal"))).is_equal(Brain.INVADE)
	# Act : il meurt (coup répété tant qu'une esquive le protège)
	for i in 240:
		if bool(rover.get("_dead")):
			break
		Combat.hit(rover, float(rover.get("max_health")) * 10.0, rover.global_position, 0.0, {"team": "enemy"})
		await get_tree().physics_frame
	assert_bool(bool(rover.get("_dead"))).is_true()
	# Assert : mort, son but est remis à « défendre » (avant : resté « envahir », il repartait sans aucun contrôle)
	for i in 30:
		await get_tree().physics_frame
		if bool(rover.get("_dead")):
			assert_str(str(_pilot(rover).get("goal"))).is_equal(Brain.DEFEND)
			assert_object(_pilot(rover).get("target")).is_null()
	# … et à la réapparition, la première réflexion part de « défendre » (conditions d'entrée revérifiées)
	var back := false
	for i in RESPAWN_TICKS:
		_clear_zone("bleu")
		_clear_zone("rouge")
		var thinks := int(_pilot(rover).get("thinks"))
		await get_tree().physics_frame
		if not bool(rover.get("_dead")) and int(_pilot(rover).get("thinks")) > thinks:
			back = true
			assert_str(str((_pilot(rover).get("last_ctx") as Dictionary)["prev_goal"])).is_equal(Brain.DEFEND)
			assert_str(Rules.zone_of(rover.global_position, director.get("layout"))).is_equal("bleu")
			break
	assert_bool(back).is_true()
	assert_array(catcher.errors).is_empty()


func test_melee_bot_damages_the_common_boss() -> void:
	# Arrange : 2 s avant la Brèche de 11:30 ; le rôdeur bleu est un héros de mêlée dont la portée, comptée de centre
	# à centre, n'atteint pas le boss (capsule plus large que la portée)
	var director: Node = await _start(CLOCK_BOSS)
	director.set("auto_send_teams", [] as Array[String])
	var rover: Node3D = _bots(director, "bleu")[1]
	var range_m := float(GameData.get_domain("hero_" + str(rover.get("hero_id")))["attack"]["range"])
	var boss: Node3D = null
	var hurt := 0.0
	var hit_from := 0.0
	var boss_radius := 0.0
	# Act
	for i in BOSS_TICKS:
		_clear_zone("bleu")
		await get_tree().physics_frame
		var centre: Node = director.get("centre_boss")
		if boss == null and bool(centre.call("alive")):
			boss = centre.get("boss")
			boss_radius = float((((boss.get_node("CollisionShape3D") as CollisionShape3D).shape) as CapsuleShape3D).radius)
		hurt = 0.0
		for h: Array in _hits:
			if boss != null and h[0] == boss and h[1] == rover:
				hurt += float(h[2])
		if hurt > 0.0:
			hit_from = Brain.flat_distance(rover.global_position, boss.global_position)
		if hurt > 0.0 or (boss != null and not bool(director.call("breach_open"))):
			break
	# Assert : le boss est sorti, il est plus large que la portée du bot, et le bot l'a blessé quand même
	assert_object(boss).is_not_null()
	assert_float(boss_radius).is_greater(range_m)
	assert_float(hurt).is_greater(0.0)
	# … depuis son bord : la portée compte le rayon de la cible (sans lui, le bot allait frapper dans le modèle du boss)
	assert_float(hit_from).is_greater_equal(boss_radius)
	if boss != null and is_instance_valid(boss):
		assert_float(Pilot.body_radius(boss, 0.0)).is_equal_approx(boss_radius, 0.01)
	assert_array(catcher.errors).is_empty()


func test_bots_stop_when_the_match_is_decided() -> void:
	# Arrange
	var director: Node = await _start(CLOCK_CALM)
	var server: Node = director.get("server")
	var bots: Array = _bots(director, "bleu") + _bots(director, "rouge")
	for i in 90:
		await get_tree().physics_frame
	# Act : partie décidée
	director.call("_finish", "bleu", "essai")
	for i in 60:
		await get_tree().physics_frame
	var at := bots.map(func(h: Node3D) -> Vector3: return h.global_position)
	for i in 90:
		await get_tree().physics_frame
	# Assert : plus aucun bot ne bouge, et le pilote ne donne plus que des trames immobiles
	assert_bool(bool(director.get("finished"))).is_true()
	for i in bots.size():
		var h: Node3D = bots[i]
		assert_float(Brain.flat_distance(h.global_position, at[i])).is_less(0.05)
		var frame: RefCounted = _pilot(h).call("next_frame", h, server, director)
		assert_vector(frame.get("move")).is_equal(Vector2.ZERO)
		assert_int(int(frame.get("buttons"))).is_equal(0)
		assert_object(_pilot(h).get("target")).is_null()
	assert_array(catcher.errors).is_empty()


func test_idle_bot_thinks_at_its_cadence() -> void:
	# Arrange : aucune cible (moitiés tenues vides), hors Brèche
	var director: Node = await _start(CLOCK_CALM)
	director.set("auto_send_teams", [] as Array[String])
	var every := float((director.get("deb") as Dictionary)["bots"]["think_every_s"])
	var bot: Node3D = _bots(director, "bleu")[0]
	for i in 30:
		_clear_zone("bleu")
		_clear_zone("rouge")
		await get_tree().physics_frame
	var before := int(_pilot(bot).get("thinks"))
	# Act : 4 s sans rien à frapper
	for i in 240:
		_clear_zone("bleu")
		_clear_zone("rouge")
		await get_tree().physics_frame
	# Assert : une réflexion par `think_every_s`, pas une par tick (avant : 240)
	var expected := int(ceil(240.0 / (every * float(Engine.physics_ticks_per_second))))
	assert_int(int(_pilot(bot).get("thinks")) - before).is_less_equal(expected + 2)
	assert_array(catcher.errors).is_empty()


func test_bot_team_keeps_its_reserve_then_spends_regularly_above_it() -> void:
	# Arrange : envois ouverts ; banque bleue tenue 1 point sous « réserve + envoi le moins cher », moitié rouge vide
	var director: Node = await _start(CLOCK_CALM)
	var send: Dictionary = (director.get("deb") as Dictionary)["bots"]["send"]
	var bank: Dictionary = (director.get("state") as RefCounted).get("rancune")
	var cheapest := INF
	for e: Dictionary in director.call("menu_entries", "bleu"):
		cheapest = minf(cheapest, float(e["price"]))
	var launched: Array = []
	director.connect("send_launched", func(team: String, kind: String, _units: int) -> void:
		if team == "bleu":
			launched.append(kind))
	# Act : 3 s sous la réserve
	for i in 180:
		bank["bleu"] = float(send["reserve"]) + cheapest - 1.0
		_clear_zone("rouge")
		await get_tree().physics_frame
	# Assert : rien ne part
	assert_array(launched).is_empty()
	# Act : banque pleine pendant deux cadences d'envoi
	var ticks := int(float(send["min_interval_s"]) * 2.0 * float(Engine.physics_ticks_per_second)) + 120
	for i in ticks:
		bank["bleu"] = 200.0
		_clear_zone("rouge")
		await get_tree().physics_frame
	# Assert : dépense régulière (un envoi par cadence, pas un par seconde), et pas deux fois le même d'affilée
	assert_int(launched.size()).is_between(2, 3)
	assert_str(str(launched[0])).is_not_equal(str(launched[1]))
	assert_array(catcher.errors).is_empty()
