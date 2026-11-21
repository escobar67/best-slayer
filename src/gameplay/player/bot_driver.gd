extends Node
## Pilote d'un héros bot local (plan multijoueur E03c, scène « coop locale ») : à chaque tick, il demande une trame au
## bot déterministe `scripted_input.gd` et l'envoie au serveur par `MatchServer.submit_input(slot, frame)`, le même
## point d'entrée que les commandes d'un joueur distant (jamais `submit_frame` directement : le serveur borne la trame).
## Posé en enfant du héros piloté (libéré avec lui) ; sa priorité de physique le fait passer après l'horloge du serveur
## et avant les héros, pour que la trame soit appliquée au tick même.
## Le motif est décalé par emplacement (cap de départ, sens de rotation, phase des attaques) pour que les bots ne se
## superposent pas. Ces réglages décrivent un outil de test, pas de l'équilibrage : le jeu en ligne ne les lit jamais.
##
## Exemple : `BotDriver.attach(hero, server, 2)`

const ScriptedInput := preload("res://src/gameplay/player/scripted_input.gd")
const SCRIPT_PATH := "res://src/gameplay/player/bot_driver.gd"

## Après MatchServer (-100), avant les héros (0).
const PHYSICS_PRIORITY := -50
## Nombre maximal d'emplacements couverts par le décalage du motif (un quart de tour par emplacement).
const PATTERN_SLOTS := 4
## Décalage de phase des boutons entre deux emplacements (ticks).
const PHASE_STEP := 37
## Trames d'avance au plus dans la file du héros (jamais d'accumulation pendant une attente).
const MAX_QUEUED := 1

## Serveur de partie qui reçoit les trames.
var server: Node
## Emplacement du héros piloté.
var slot := 0
## Bot déterministe (motif décalé selon `slot` par `configure`).
var bot: RefCounted = ScriptedInput.new()
## Héros piloté (le parent).
var hero: Node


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
	server.call("submit_input", slot, bot.call("next_frame"))
