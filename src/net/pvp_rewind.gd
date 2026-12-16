extends RefCounted
## Compensation de latence des coups héros → héros du Débordement en ligne (lot 10 du plan PvP ; ADR-0015 point 6 et
## « Précisions » ; GDD `multijoueur-pvp.md`, Latence : 150 ms au plus). Hôte seulement.
## L'hôte note la position de chaque héros à la fin de chaque tick (`record`, `PositionHistory`). Quand un héros piloté
## par un INVITÉ porte un COUP DIRECT (mêlée, plongeon, ruée : `HitQuery.direct(héros)` juste avant la requête),
## `HitQuery` demande ici de rejuger les héros ADVERSES là où cet invité les voyait : à leur position d'il y a
## `RTT + délai d'interpolation PvP + tampon d'entrées de l'hôte`, plafonnée par `net.json > pvp_rewind_max_ms`.
## Pourquoi RTT entier : l'invité voit le monde avec le retard du trajet descendant (RTT/2) plus l'interpolation, et
## son entrée met encore RTT/2 à monter, plus le tampon de l'hôte (`prediction_buffer_target` ticks).
## Aucun corps n'est déplacé : au lieu de reculer la cible, la forme du coup est décalée de (position actuelle −
## position passée), ce qui revient au même pour une cible qui ne tourne pas (capsule droite), avec la forme exacte du
## coup. Jugés au présent, jamais rembobinés : hôte et bots (aucun aller-retour mesuré), monstres, projectiles (tête
## chercheuse comprise), traînées, échos et effets différés (Second souffle), quel que soit leur lanceur : l'attaquant
## n'est jamais deviné, il est nommé par `HitQuery.direct`. La fenêtre de duel (Brèche ouverte) est notée à chaque tick
## et jugée au tick rembobiné (`duel_open_at`) : l'invité a la même fenêtre que l'hôte. `Combat.apply` et l'hôte
## restent seuls juges.
##
## Exemple (fait par la session de l'hôte) :
##   var rewind := PvpRewind.new(config)
##   rewind.set_rtt(2, 80.0)                 # invité de l'emplacement 2 : 80 + 100 + 33 = 213 → plafonné à 150 ms
##   rewind.record(tick - 1, server.heroes(), PvpHeroCombat.duels_open)   # avant la simulation du tick `tick`
##   HitQuery.rewind = rewind

const PositionHistory := preload("res://src/net/position_history.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

const TICK_MS := 1000.0 / 60.0
## Calque des héros (= HitQuery.LAYER_HERO).
const LAYER_HERO := 2
## Écart (m) sous lequel la position passée vaut la position actuelle : la requête normale suffit.
const SAME_M := 0.01

var history: RefCounted
## Partie (MatchServer) à laquelle ce rembobinage appartient : elle le retire de `HitQuery` en quittant l'arbre.
var server: Node
var config := {}
## Ticks de rembobinage par emplacement (invités mesurés seulement ; absent = 0).
var rewind_ticks := {}
## Mesure : requêtes rejugées, héros ajoutés (touchés dans le passé seulement) et retirés (touchés au présent seulement).
var counters := {"rewound": 0, "added": 0, "removed": 0}
## Dernier héros adverse rejugé (mesure) : {attacker, victim, tick, past_tick, past, current, was_hit, hit}.
var last := {}
## Outil de mesure seulement : si c'est un tableau, chaque héros adverse rejugé y est ajouté (voir `last`).
var trace: Variant = null
var _now := 0
var _heroes := {}
## Fenêtre de duel par tick noté.
var _duels := {}


func _init(cfg: Dictionary = {}, hz: int = 60) -> void:
	config = cfg
	history = PositionHistory.new(float(cfg.get("pvp_rewind_max_ms", 150.0)), hz)


## Délai d'interpolation (ms) des répliques en PvP à `hz` instantanés par seconde : `pvp_interp_delay_ms`, jamais sous
## 2 périodes d'instantané (règle du projet, `net.json > _interp_delay_ms`) : 100 ms à 20 /s, 133 ms au repli à 15 /s,
## 66 ms à 30 /s. Pure. Lu par l'invité (`replica_world.gd`) et par la formule de l'hôte.
static func interp_ms(cfg: Dictionary, hz: int = 0) -> float:
	var rate := hz if hz > 0 else int(cfg.get("snapshot_hz", 20))
	return maxf(float(cfg.get("pvp_interp_delay_ms", cfg.get("interp_delay_ms", 100.0))), 2000.0 / float(maxi(rate, 1)))


## Rembobinage (ms) d'un invité dont l'aller-retour mesuré est `rtt_ms`, à `hz` instantanés par seconde : RTT +
## interpolation PvP + tampon d'entrées de l'hôte, dans [0, pvp_rewind_max_ms]. Pure.
## Exemple (20 /s, tampon 2 ticks) : rtt 10 ms → 10 + 100 + 33 = 143 ms ; dès 17 ms d'aller-retour : 150 (plafond).
static func rewind_ms(rtt_ms: float, cfg: Dictionary, hz: int = 0) -> float:
	var wanted := maxf(rtt_ms, 0.0) + interp_ms(cfg, hz) + float(cfg.get("prediction_buffer_target", 2.0)) * TICK_MS
	return clampf(wanted, 0.0, float(cfg.get("pvp_rewind_max_ms", 150.0)))


## Aller-retour (ms) à partir duquel le plafond `pvp_rewind_max_ms` est atteint (0 : toujours atteint). Pure.
static func cap_rtt_ms(cfg: Dictionary, hz: int = 0) -> float:
	return maxf(float(cfg.get("pvp_rewind_max_ms", 150.0)) - interp_ms(cfg, hz)
		- float(cfg.get("prediction_buffer_target", 2.0)) * TICK_MS, 0.0)


## Ticks de rembobinage pour `rtt_ms` : arrondi au tick INFÉRIEUR, jamais au-delà du plafond. Pure.
static func ticks_for(rtt_ms: float, cfg: Dictionary, hz: int = 0) -> int:
	return int(floor(rewind_ms(rtt_ms, cfg, hz) / TICK_MS + 0.001))


## Forme d'un coup décalée pour juger une cible à sa position passée `past` sans la déplacer de `current`. Pure.
static func shifted(xform: Transform3D, current: Vector3, past: Vector3) -> Transform3D:
	return Transform3D(xform.basis, xform.origin + (current - past))


## Aller-retour mesuré de l'invité de `slot` (ms) : fixe son rembobinage. `hz` : instantanés par seconde en cours.
func set_rtt(slot: int, rtt_ms: float, hz: int = 0) -> void:
	rewind_ticks[slot] = ticks_for(rtt_ms, config, hz)


## Note la position des héros `heroes` à la FIN du tick `tick` et l'état de la fenêtre de duel à ce tick. À appeler une
## fois par tick, avant la simulation du tick `tick + 1` : pendant cette simulation, « maintenant » vaut `tick + 1`, et
## un recul de N ticks relit la fin du tick `tick + 1 − N` (jamais un tick de plus, quel que soit l'ordre des héros).
func record(tick: int, heroes: Array, duels_open: bool = true) -> void:
	_now = tick + 1
	_heroes = {}
	var positions := {}
	for h: Variant in heroes:
		if is_instance_valid(h) and h is Node3D:
			var slot := int((h as Node).get("slot"))
			_heroes[slot] = h
			positions[slot] = (h as Node3D).global_position
	history.call("record", tick, positions)
	_duels[tick] = duels_open
	_duels.erase(tick - int(history.call("kept")))


## Héros dont le coup direct `attacker` est rembobiné (piloté par un invité mesuré, en équipe de PvP), sinon null.
func rewound(attacker: Variant) -> Node:
	if attacker != null and is_instance_valid(attacker) and attacker is Node and (attacker as Node).get("slot") != null \
			and int(rewind_ticks.get(int((attacker as Node).get("slot")), 0)) > 0 \
			and (attacker as Node).get("pvp_team") != null and str((attacker as Node).get("pvp_team")) != "":
		return attacker
	return null


## Tick relu pour un coup direct de l'invité de `attacker_slot` (le tick en cours sans rembobinage).
func past_tick(attacker_slot: int) -> int:
	return maxi(_now - int(rewind_ticks.get(attacker_slot, 0)), int(history.call("oldest_allowed", _now)))


## Position du héros de `slot` vue par l'attaquant de `attacker_slot` (sa position actuelle sans rembobinage).
func past_position(slot: int, attacker_slot: int, fallback := Vector3.ZERO) -> Vector3:
	return history.call("position_of", slot, _now - int(rewind_ticks.get(attacker_slot, 0)), _now, fallback)


## Fenêtre de duel (Brèche ouverte) au tick que voyait l'invité de `attacker_slot` ; `fallback` si ce tick n'est pas noté.
func duel_open_at(attacker_slot: int, fallback: bool = true) -> bool:
	return bool(_duels.get(past_tick(attacker_slot), fallback))


## Résultat `found` d'une requête de coup DIRECT de `attacker` (`shape` placée en `xform`) rejugé pour ses héros
## adverses : chacun compte s'il était touché à sa position passée, pas à sa position actuelle. `exclude` : exclus de la
## requête. `query` : requête physique brute (`HitQuery._query`). Attaquant non rembobiné : `found` tel quel.
## Pose aussi la fenêtre de duel du tick rembobiné pour ce coup (`PvpHeroCombat.judge_at`).
func resolve(world: World3D, shape: Shape3D, xform: Transform3D, exclude: Array, found: Array[Node3D], query: Callable,
		attacker: Variant = null) -> Array[Node3D]:
	attacker = rewound(attacker)
	if attacker == null:
		return found
	var team := str(attacker.get("pvp_team"))
	var a_slot := int(attacker.get("slot"))
	counters["rewound"] = int(counters["rewound"]) + 1
	PvpHeroCombat.judge_at(attacker, _now, duel_open_at(a_slot, PvpHeroCombat.duels_open))
	for slot: int in _heroes:
		var h: Variant = _heroes[slot]
		if not is_instance_valid(h) or h == attacker or exclude.has(h) or str((h as Node).get("pvp_team")) == team:
			continue
		var current: Vector3 = (h as Node3D).global_position
		var past := past_position(slot, a_slot, current)
		var was_hit: bool = found.has(h)
		last = {"attacker": a_slot, "victim": slot, "tick": _now, "past_tick": past_tick(a_slot), "past": past,
			"current": current, "was_hit": was_hit, "hit": was_hit}
		if current.distance_to(past) < SAME_M:
			_note(last)
			continue
		var hit_then := (query.call(world, shape, shifted(xform, current, past), LAYER_HERO, exclude) as Array).has(h)
		last["hit"] = hit_then
		if hit_then and not was_hit:
			found.append(h)
			counters["added"] = int(counters["added"]) + 1
		elif was_hit and not hit_then:
			found.erase(h)
			counters["removed"] = int(counters["removed"]) + 1
		_note(last)
	return found


func _note(entry: Dictionary) -> void:
	if trace != null:
		trace.append(entry.duplicate())
