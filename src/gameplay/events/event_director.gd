extends Node
## Directeur des événements aléatoires (GDD Événements aléatoires, n° 15) — côté serveur.
## Après les vagues listées dans `events.json` (`windows_after_waves`), il tire UN événement dans le flux `events` :
##   - `altar` : un Autel du Pacte apparaît dans l'arène pour `poi_seconds`, puis disparaît (l'ignorer ne coûte rien) ;
##   - `anomaly` : une règle temporaire est posée sur tous les héros (source `event:<id>`) pendant `anomaly_seconds`.
## Jamais pendant un boss : pas de fenêtre si le boss arrive après la pause, et tout est retiré à l'arrivée d'un boss.
## Aucune référence à l'interface : `event_announced` (bandeau) et `pact_made` (offre épique) sont des signaux.
##
##   director.setup(server, mode, is_free)          # par le directeur de vagues, une fois la partie démarrée
##   director.on_wave_cleared(wave, boss_next)      # fin de vague
##   director.request_pact(hero) -> {ok, reason}    # l'autel, au contact + [Interagir]

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const EventAltar := preload("res://src/gameplay/events/event_altar.gd")

## Un événement apparaît (bandeau du HUD) : libellé et sous-titre viennent des données.
signal event_announced(event_id: String, label: String, sub: String)
## Un événement prend fin (utilisé, expiré, anomalie terminée ou retiré par un boss).
signal event_ended(event_id: String, why: String)
## Un héros a conclu un pacte : le joueur `slot` reçoit une offre d'objets au moins épique.
signal pact_made(slot: int, pacts_done: int)

var cfg := {}
var mode := "complete"
var server: Node

## Événement en cours ("" sinon), son type et le temps qui lui reste (secondes de jeu).
var active_id := ""
var active_kind := ""
var time_left := 0.0
## Pactes conclus par emplacement de joueur pendant la partie (sauvegardés à la suspension).
var pacts := {}

var _altar: Area3D
var _is_free: Callable
var _anomaly_heroes: Array[Node3D] = []


## Branche le directeur sur la partie. `is_free(pos)` : sol libre (requête physique du directeur de vagues).
func setup(match_server: Node, match_mode: String, is_free: Callable = Callable()) -> void:
	server = match_server
	mode = match_mode
	cfg = GameData.get_domain("events")
	_is_free = is_free


## Fin de vague (R1, R4) : ouvre une fenêtre si la vague est prévue et qu'aucun boss n'arrive juste après.
## Renvoie l'identifiant tiré ("" sinon).
func on_wave_cleared(wave: int, boss_next: bool) -> String:
	if server == null or not Rng.is_authority() or bool(server.call("is_over")) or boss_next:
		return ""
	if active_id != "" or not EventRules.is_window(wave, cfg, mode):
		return ""
	var id := EventRules.draw(cfg, wave, Rng.stream("events"))
	if id == "":
		return ""
	start_event(id)
	return id


## Démarre l'événement `id` (tirage déjà fait, ou test). Renvoie false s'il est inconnu.
func start_event(id: String) -> bool:
	var e: Dictionary = (cfg.get("events", {}) as Dictionary).get(id, {})
	if e.is_empty():
		return false
	clear("replaced")
	active_id = id
	active_kind = str(e.get("kind", ""))
	match active_kind:
		"altar":
			time_left = float(cfg.get("poi_seconds", 60.0))
			_spawn_altar()
		"anomaly":
			time_left = float(cfg.get("anomaly_seconds", 60.0))
			_apply_anomaly(e)
		_:
			active_id = ""
			return false
	event_announced.emit(id, tr(str(e.get("label", id))), tr(str(e.get("sub", ""))))
	return true


## Retire l'événement en cours (boss, fin de partie, expiration). Ignorer un événement ne coûte rien (CA-04).
func clear(why: String = "removed") -> void:
	if active_id == "":
		return
	var id := active_id
	if is_instance_valid(_altar):
		_altar.queue_free()
	_altar = null
	_remove_anomaly()
	active_id = ""
	active_kind = ""
	time_left = 0.0
	event_ended.emit(id, why)


func _physics_process(delta: float) -> void:
	if active_id == "":
		return
	if server != null and bool(server.call("is_over")):
		clear("match_over")
		return
	time_left -= delta
	if time_left <= 0.0:
		clear("expired")


# --- Autel du Pacte (F2) ------------------------------------------------------------------------------

## Autel posé (null sinon).
func altar() -> Area3D:
	return _altar if is_instance_valid(_altar) else null


func _altar_cfg() -> Dictionary:
	return (cfg.get("events", {}) as Dictionary).get("autel_pacte", {})


## Emplacement de joueur d'un héros (1 en solo).
func slot_of(hero: Node3D) -> int:
	var heroes: Array = server.call("heroes") if server != null else []
	return maxi(heroes.find(hero), 0) + 1


## Pactes déjà conclus par ce héros pendant la partie.
func pacts_of(hero: Node3D) -> int:
	return int(pacts.get(slot_of(hero), 0))


## Raison du refus d'un pacte pour ce héros ("" = accepté) : mort, partie finie, plancher de PV max.
func pact_refusal(hero: Node3D) -> String:
	if active_kind != "altar" or not is_instance_valid(_altar):
		return "no_altar"
	if server == null or bool(server.call("is_over")):
		return "match_over"
	if not is_instance_valid(hero) or bool(hero.get("_dead")):
		return "dead"
	var altar_cfg := _altar_cfg()
	var done := pacts_of(hero)
	if not EventRules.pact_allowed(EventRules.kept_after(done, altar_cfg), EventRules.pact_cost(done, altar_cfg), altar_cfg):
		return "floor"
	return ""


## Invite de l'autel pour ce héros : coût du prochain pacte, ou raison du refus.
func altar_prompt(hero: Node3D) -> String:
	var refusal := pact_refusal(hero)
	if refusal == "floor":
		return tr("PV max trop bas pour un autre pacte")
	if refusal != "":
		return ""
	var pct := roundi(EventRules.pact_cost(pacts_of(hero), _altar_cfg()) * 100.0)
	return tr("[%s]  −%d %% PV max  →  objet épique") % [Settings.binding_label("interact", "kb"), pct]


## Pacte (serveur seul) : PV max × (1 − coût) sous la source `event:autel_pacte:<n>`, puis offre épique.
## L'autel reste en place : un autre joueur peut aussi pactiser (R7). Renvoie {ok, reason}.
func request_pact(hero: Node3D) -> Dictionary:
	if not Rng.is_authority():
		return {"ok": false, "reason": "not_authority"}
	var refusal := pact_refusal(hero)
	if refusal != "":
		return {"ok": false, "reason": refusal}
	var done := pacts_of(hero)
	_apply_pact(hero, done)
	var slot := slot_of(hero)
	pacts[slot] = done + 1
	pact_made.emit(slot, done + 1)
	return {"ok": true, "reason": ""}


func _apply_pact(hero: Node3D, index: int) -> void:
	var block: RefCounted = hero.get("stat_block")
	if block == null:
		return
	var cost := EventRules.pact_cost(index, _altar_cfg())
	block.add_modifier(&"max_health", "mult", 1.0 - cost, EventRules.source("autel_pacte", index))


func _spawn_altar() -> void:
	var parent := get_parent()
	if parent == null:
		return
	_altar = EventAltar.new()
	_altar.name = "EventAltar"
	_altar.director = self
	_altar.position = _altar_position()
	parent.add_child(_altar)


## Position de l'autel : anneau autour du centre de l'arène, sol libre, à distance des héros (flux `events`).
func _altar_position() -> Vector3:
	var rng: RefCounted = Rng.stream("events")
	var rmin := float(cfg.get("poi_ring_min", 5.0))
	var rmax := float(cfg.get("poi_ring_max", 12.0))
	var min_hero := float(cfg.get("poi_hero_distance", 3.5))
	var heroes: Array = server.call("heroes") if server != null else []
	var fallback := Vector3.ZERO
	for attempt in int(cfg.get("poi_attempts", 20)):
		var angle: float = rng.call("range_f", 0.0, TAU)
		var radius: float = rng.call("range_f", rmin, rmax)
		var pos := Vector3(cos(angle) * radius, 0.0, sin(angle) * radius)
		if attempt == 0:
			fallback = pos
		var near := false
		for h: Variant in heroes:
			if is_instance_valid(h) and Vector2(pos.x - (h as Node3D).global_position.x,
					pos.z - (h as Node3D).global_position.z).length() < min_hero:
				near = true
		if near or (_is_free.is_valid() and not bool(_is_free.call(pos))):
			continue
		return pos
	return fallback


# --- Anomalie (F4) ------------------------------------------------------------------------------------

func _apply_anomaly(e: Dictionary) -> void:
	_anomaly_heroes.clear()
	var heroes: Array = server.call("heroes") if server != null else []
	for h: Variant in heroes:
		if not is_instance_valid(h):
			continue
		var block: RefCounted = (h as Node3D).get("stat_block")
		if block == null:
			continue
		for mod: Dictionary in e.get("modifiers", []):
			var stat := StringName(str(mod.get("stat", "")))
			if block.call("has_stat", stat):
				block.call("add_modifier", stat, str(mod.get("layer", "add")), float(mod.get("value", 0.0)),
					EventRules.source(active_id))
		_anomaly_heroes.append(h)


func _remove_anomaly() -> void:
	if active_kind != "anomaly":
		return
	for h in _anomaly_heroes:
		if is_instance_valid(h) and h.get("stat_block") != null:
			(h.get("stat_block") as RefCounted).call("remove_source", EventRules.source(active_id))
	_anomaly_heroes.clear()


# --- Suspension ---------------------------------------------------------------------------------------

## Suspension (entre deux vagues) : seuls les pactes sont gardés ; l'événement en cours est retiré (supposé au GDD).
func snapshot() -> Dictionary:
	var out := {}
	for slot: Variant in pacts:
		out[str(slot)] = int(pacts[slot])
	return {"pacts": out}


## Reprise : repose les pactes sur les héros (les PV max retrouvent leur valeur d'avant la suspension).
func restore(data: Dictionary) -> void:
	pacts.clear()
	var heroes: Array = server.call("heroes") if server != null else []
	var saved: Dictionary = data.get("pacts", {})
	for key: Variant in saved:
		var slot := int(str(key))
		var count := int(saved[key])
		pacts[slot] = count
		if slot - 1 < heroes.size() and is_instance_valid(heroes[slot - 1]):
			for i in count:
				_apply_pact(heroes[slot - 1], i)
