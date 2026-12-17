extends RefCounted
## File des messages du HUD PvP (Débordement, lot 5) : une zone d'écran par type de message, chacune avec sa propre file
## (`hud_announce_queue.gd` : priorités, durée, attente bornée). Deux messages ne se recouvrent donc jamais : dans une
## zone, au plus `max_visible` lignes empilées ; d'une zone à l'autre, des emplacements distincts.
## Zones : `alert` (centre, grand, événements rares : mort subite, fin), `breach` (ligne courte sous le bandeau du
## haut : Brèches, boss commun, débordement), `feed` (fil haut droit, petit : envois, malédictions, cadeaux), `refusal`
## (refus d'un envoi), `guide` (consignes de la première partie).
## Réglages : `hud.json > pvp_hud > messages` ({fade_s, zones: {zone: {max_visible, max_pending}}, kinds: {kind:
## {zone, priority, seconds}}}). Modèle pur, sans nœud.
##
##   var feed := PvpMessageFeed.new(cfg)
##   feed.push("breach_open", "LES BRÈCHES S'OUVRENT")
##   feed.tick(delta)
##   for e in feed.lines("breach"): e["title"]

const Queue := preload("res://src/ui/hud_announce_queue.gd")

var cfg: Dictionary
var _queues := {}


func _init(p_cfg: Dictionary = {}) -> void:
	cfg = p_cfg
	var zones: Dictionary = cfg.get("zones", {})
	for zone: String in zones:
		_queues[zone] = Queue.new(zones[zone] as Dictionary)


## Zone d'un genre de message (« » s'il est inconnu).
func zone_of(kind: String) -> String:
	return str(((cfg.get("kinds", {}) as Dictionary).get(kind, {}) as Dictionary).get("zone", ""))


## Ajoute le message `kind` (zone, priorité et durée lues dans `kinds`). `extra` : champs libres pour la vue (ton,
## forme). Renvoie l'entrée, ou {} si le genre est inconnu ou si la file de sa zone est pleine de plus prioritaires.
func push(kind: String, title: String, sub := "", extra: Dictionary = {}) -> Dictionary:
	var k: Dictionary = (cfg.get("kinds", {}) as Dictionary).get(kind, {})
	var q: Queue = _queues.get(str(k.get("zone", "")))
	if q == null:
		return {}
	return q.push(kind, title, sub, int(k.get("priority", 0)), float(k.get("seconds", 2.5)), 0.0, extra)


## Message persistant (`seconds` < 0) : le pose s'il n'y est pas, met son texte à jour sinon.
func hold(kind: String, title: String, sub := "", extra: Dictionary = {}) -> void:
	var q: Queue = _queues.get(zone_of(kind))
	if q == null:
		return
	for list: Array in [q.visible, q.pending]:
		for e: Dictionary in list:
			if e["kind"] == kind:
				e["title"] = title
				e["sub"] = sub
				return
	push(kind, title, sub, extra)


## Retire tous les messages du genre `kind` (ex. le débordement a cessé).
func remove_kind(kind: String) -> void:
	var q: Queue = _queues.get(zone_of(kind))
	if q != null:
		q.remove_kind(kind)


func tick(delta: float) -> void:
	for q: Queue in _queues.values():
		q.tick(delta)


## Lignes affichées de la zone, de la plus prioritaire à la moins prioritaire.
func lines(zone: String) -> Array[Dictionary]:
	var q: Queue = _queues.get(zone)
	return q.visible if q != null else ([] as Array[Dictionary])


## Lignes en attente de la zone.
func waiting(zone: String) -> Array[Dictionary]:
	var q: Queue = _queues.get(zone)
	return q.pending if q != null else ([] as Array[Dictionary])


## Opacité d'une ligne : fondu d'entrée et de sortie de `fade_s`.
func alpha_of(e: Dictionary) -> float:
	var fade := float(cfg.get("fade_s", 0.4))
	if fade <= 0.0:
		return 1.0
	return minf(clampf(float(e["age"]) / fade, 0.0, 1.0), Queue.alpha_of(e, fade))


func clear() -> void:
	for q: Queue in _queues.values():
		q.clear()
