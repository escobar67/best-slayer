extends Node
## Observateur des boss adaptatifs (GDD Boss adaptatifs, n° 13, R1 à R8) — côté serveur, toute la partie.
## Écoute les esquives (dash) de chaque héros inscrit, compte leur direction vue depuis la caméra du joueur
## (trame d'entrées : `InputFrame.move`), fait décroître les compteurs avec le temps de partie, et répond aux boss :
## « quels poids pour ce héros ? ». Aucun hasard, aucune référence à l'interface : l'annonce passe par un signal.
##
##   observer.setup(server)                                   # par le directeur de vagues
##   var profiles := observer.profiles()                      # le boss fige les profils à l'apparition et à chaque phase
##   observer.announce(slot, habit, boss_data)                # premier contre appliqué → sous-titre (une fois)

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossAdaptive := preload("res://src/gameplay/bosses/boss_adaptive.gd")

## Un boss applique pour la première fois le contre d'une habitude du joueur `slot` : le HUD affiche `line`.
signal habit_announced(slot: int, habit: String, boss_name: String, line: String)

var server: Node
var cfg := {}
var model: RefCounted
## Héros déjà écoutés (identifiant d'instance → vrai).
var _wired := {}


func setup(match_server: Node) -> void:
	server = match_server
	cfg = (GameData.get_domain("bosses").get("adaptive", {}) as Dictionary)
	model = BossAdaptive.new(cfg)


func _ready() -> void:
	add_to_group("boss_observer")
	if model == null:
		setup(server)


## Faux si l'adaptation est coupée dans les données (`adaptive.enabled`).
func enabled() -> bool:
	return bool(cfg.get("enabled", true))


func _physics_process(delta: float) -> void:
	if server == null or not Rng.is_authority():
		return
	_wire_heroes()
	model.call("advance", delta)


## Branche les héros inscrits (coop : un invité peut arriver après le début de la partie).
func _wire_heroes() -> void:
	if not server.has_method("heroes"):
		return
	for h: Variant in server.call("heroes"):
		if not is_instance_valid(h):
			continue
		var id := (h as Node).get_instance_id()
		if _wired.has(id) or not (h as Node).has_signal("dashed"):
			continue
		_wired[id] = true
		(h as Node).connect("dashed", _on_dashed.bind(h))


func _on_dashed(_direction: Vector3, hero: Node3D) -> void:
	if not Rng.is_authority() or not is_instance_valid(hero):
		return
	var frame: RefCounted = hero.get("last_frame")
	if frame == null:
		return
	record(slot_of(hero), frame.get("move") as Vector2)


## Compte une esquive (exposé pour les tests et le rejeu). Renvoie l'habitude comptée.
func record(slot: int, move: Vector2) -> String:
	if slot < 1:
		return ""
	return str(model.call("record_dodge", slot, move))


## Emplacement du héros (1 en solo, 0 s'il n'est pas dans la partie).
func slot_of(hero: Node) -> int:
	if server != null and server.has_method("slot_of_hero"):
		return int(server.call("slot_of_hero", hero))
	return 1


## Profils figés de tous les joueurs observés : slot -> [{habit, share, force}] (vide si l'adaptation est coupée).
func profiles() -> Dictionary:
	var out := {}
	if not enabled():
		return out
	for slot: Variant in model.get("counts"):
		var p: Array = model.call("profile", int(slot))
		if not p.is_empty():
			out[int(slot)] = p
	return out


## Annonce (R6) : la première fois qu'un contre d'une habitude du joueur s'applique, sous-titre de boss.
## Renvoie vrai si l'annonce part.
func announce(slot: int, habit: String, boss_data: Dictionary) -> bool:
	if not bool(model.call("take_announcement", slot, habit)):
		return false
	var lines: Dictionary = cfg.get("lines", {})
	var own: Dictionary = (boss_data.get("adaptive", {}) as Dictionary).get("lines", {})
	var line := str(own.get(habit, lines.get(habit, "")))
	habit_announced.emit(slot, habit, str(boss_data.get("name", "")), line)
	return true


func snapshot() -> Dictionary:
	return model.call("snapshot")


func restore(data: Dictionary) -> void:
	model.call("restore", data)
