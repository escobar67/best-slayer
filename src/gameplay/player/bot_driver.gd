extends Node
## Pilote d'un héros bot local (plan multijoueur E03c, scène « coop locale ») : à chaque tick, il demande une trame au
## bot déterministe `scripted_input.gd` et l'envoie au serveur par `MatchServer.submit_input(slot, frame)`, le même
## point d'entrée que les commandes d'un joueur distant (jamais `submit_frame` directement : le serveur borne la trame).
## Posé en enfant du héros piloté (libéré avec lui) ; sa priorité de physique le fait passer après l'horloge du serveur
## et avant les héros, pour que la trame soit appliquée au tick même.
## Le motif est décalé par emplacement (cap de départ, sens de rotation, phase des attaques) pour que les bots ne se
## superposent pas. Ces réglages décrivent un outil de test, pas de l'équilibrage : le jeu en ligne ne les lit jamais.
##
## Offres (plan multijoueur E05a) : le bot prend la première carte de chaque offre mise dans sa réserve, par la même
## demande que l'écran d'un joueur (`MatchServer.request_offer_choice`) ; sa réserve ne s'accumule donc jamais.
##
## Débordement (plan PvP lot 7) : en partie PvP avec un directeur de Débordement, les trames viennent du pilote
## `pvp_bot_pilot.gd` (défense du Fanal, invasion en Brèche, boss commun) et non plus du motif en cercle.
##
## Exemple : `BotDriver.attach(hero, server, 2)`

const ScriptedInput := preload("res://src/gameplay/player/scripted_input.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const PvpBotPilot := preload("res://src/gameplay/pvp/pvp_bot_pilot.gd")
const ManchesBotPilot := preload("res://src/gameplay/pvp/manches_bot_pilot.gd")
const SCRIPT_PATH := "res://src/gameplay/player/bot_driver.gd"

## Après MatchServer (-100), avant les héros (0).
const PHYSICS_PRIORITY := -50
## Nombre maximal d'emplacements couverts par le décalage du motif (un quart de tour par emplacement).
const PATTERN_SLOTS := 4
## Décalage de phase des boutons entre deux emplacements (ticks).
const PHASE_STEP := 37
## Trames d'avance au plus dans la file du héros (jamais d'accumulation pendant une attente).
const MAX_QUEUED := 1
## Réanimation (plan multijoueur E04) : un bot vivant à moins de REVIVE_SEEK m (au sol) de la stèle d'un allié y
## marche, puis reste immobile à moins de REVIVE_STOP m du centre (dans le cercle de réanimation, 2,5 m).
const REVIVE_SEEK := 12.0
const REVIVE_STOP := 1.0

## Serveur de partie qui reçoit les trames.
var server: Node
## Emplacement du héros piloté.
var slot := 0
## Bot déterministe (motif décalé selon `slot` par `configure`).
var bot: RefCounted = ScriptedInput.new()
## Héros piloté (le parent).
var hero: Node
## Pilote du Débordement (créé à la première trame d'une partie PvP dotée d'un directeur) ; null ailleurs.
var pvp_pilot: RefCounted
var _pvp_director: Node


## Crée le pilote du héros `target` (emplacement `p_slot`) et l'ajoute comme enfant. Renvoie le pilote.
static func attach(target: Node, match_server: Node, p_slot: int) -> Node:
	var driver: Node = (load(SCRIPT_PATH) as GDScript).new()
	driver.name = "BotDriver"
	driver.set("server", match_server)
	driver.call("configure", p_slot)
	target.add_child(driver)
	return driver


## Décale le motif du bot selon l'emplacement : cap de départ (un quart de tour par emplacement), sens de rotation
## alterné, phase des boutons. Fonction déterministe de `p_slot` seul.
func configure(p_slot: int) -> void:
	slot = p_slot
	var index := posmod(p_slot - 1, PATTERN_SLOTS)
	bot.set("yaw_start", TAU * float(index) / float(PATTERN_SLOTS))
	if index % 2 == 1:
		bot.set("yaw_step", -float(bot.get("yaw_step")))
	bot.set("tick", index * PHASE_STEP)


func _enter_tree() -> void:
	process_physics_priority = PHYSICS_PRIORITY
	hero = get_parent()


func _ready() -> void:
	if server != null and server.has_signal("offer_reserved") and not server.is_connected("offer_reserved", _on_offer_reserved):
		server.connect("offer_reserved", _on_offer_reserved)


func _exit_tree() -> void:
	if Combat.events().damage_taken.is_connected(_on_damage_taken):
		Combat.events().damage_taken.disconnect(_on_damage_taken)
	if is_instance_valid(server) and server.is_connected("offer_reserved", _on_offer_reserved):
		server.disconnect("offer_reserved", _on_offer_reserved)


## Une offre vient d'entrer dans la réserve d'un joueur : celle de ce bot est prise (première carte) après le tick.
func _on_offer_reserved(offer_slot: int, offer_id: int) -> void:
	var own: Variant = hero.get("slot") if is_instance_valid(hero) else null
	if own != null and int(own) == offer_slot:
		_take_offer.call_deferred(offer_slot, offer_id)


func _take_offer(offer_slot: int, offer_id: int) -> void:
	if is_instance_valid(server) and not bool(server.call("is_over")):
		server.call("request_offer_choice", offer_slot, offer_id, 0)


func _physics_process(_delta: float) -> void:
	if server == null or not is_instance_valid(server) or not is_instance_valid(hero):
		return
	if bool(server.call("is_over")):
		return
	var queue: Variant = hero.get("_frame_queue")
	if queue is Array and (queue as Array).size() >= MAX_QUEUED:
		return
	var own: Variant = hero.get("slot")
	if own != null and int(own) >= 1:
		slot = int(own)   # l'emplacement attribué par le serveur fait foi (il a pu changer à l'inscription)
	var revive: RefCounted = null
	# Court-circuit sans copie : la liste des héros à terre n'est lue que s'il y en a un
	if str(server.get("team_mode")) == "coop" and server.has_method("has_downed") and bool(server.call("has_downed")) \
			and not bool(hero.get("_dead")):
		revive = revive_frame((hero as Node3D).global_position, server.call("downed"), slot)
	var frame: RefCounted = revive if revive != null else _pvp_frame()
	server.call("submit_input", slot, frame if frame != null else bot.call("next_frame"))


## Débordement (plan PvP lot 7) : trame du pilote PvP (`pvp_bot_pilot.gd` : défendre, envahir, boss commun) dès que la
## partie a un directeur de Débordement ; null sinon (le motif scripté reprend : coop, harnais réseau).
func _pvp_frame() -> RefCounted:
	if str(server.get("team_mode")) != "pvp" or not (hero is Node3D) or not hero.is_inside_tree():
		return null
	if not is_instance_valid(_pvp_director):
		_pvp_director = get_tree().get_first_node_in_group(&"pvp_director")
		if _pvp_director == null or not (_pvp_director.has_method("breach_open") or _pvp_director.has_method("fighting")):
			return null
	if pvp_pilot == null:
		# Manches de la Faille : pilote du duel en manches (`manches_bot_pilot.gd`) ; Débordement : pilote du Fanal
		pvp_pilot = ManchesBotPilot.new() if _pvp_director.has_method("fighting") else PvpBotPilot.new()
		Combat.events().damage_taken.connect(_on_damage_taken)
	return pvp_pilot.call("next_frame", hero, server, _pvp_director)


## Coup reçu par le héros piloté : son auteur est donné au pilote PvP (riposte au héros adverse qui le frappe au boss).
func _on_damage_taken(packet: RefCounted, target: Object) -> void:
	if target == hero and pvp_pilot != null and pvp_pilot.has_method("note_hit"):
		pvp_pilot.call("note_hit", packet.get("source"))


## Trame qui mène le bot de l'emplacement `own_slot` (en `pos`) vers la stèle d'allié la plus proche à moins de
## REVIVE_SEEK m, immobile une fois à REVIVE_STOP m ; null s'il n'y en a pas (le motif habituel reprend).
## `downs` : MatchServer.downed(). Fonction déterministe des positions seules (lacet 0 : `move` est en axes du monde).
static func revive_frame(pos: Vector3, downs: Array, own_slot: int) -> RefCounted:
	var best := INF
	var target := Vector3.ZERO
	for d: Dictionary in downs:
		if int(d.get("slot", 0)) == own_slot:
			continue
		var p: Vector3 = d.get("pos", Vector3.ZERO)
		var dist := Vector2(p.x - pos.x, p.z - pos.z).length()
		if dist <= REVIVE_SEEK and dist < best:
			best = dist
			target = p
	if best == INF:
		return null
	var to := Vector2(target.x - pos.x, target.z - pos.z)
	var move := Vector2.ZERO if to.length() <= REVIVE_STOP else to.normalized()
	return InputFrame.make(0, move, 0.0, 0)
