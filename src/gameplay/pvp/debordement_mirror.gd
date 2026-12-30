extends Node
## Miroir du mode Débordement chez l'INVITÉ d'une partie en ligne (lot 10 du plan PvP ; GDD `multijoueur-pvp.md` D2, D5 ;
## ADR-0015 point 5). L'invité n'a pas de directeur (`debordement_director.gd` ne tourne que chez l'hôte) : ce nœud
## garde le dernier état reçu de l'hôte (`apply_state`, `pvp_state_codec.gd`) et rejoue ses événements ponctuels
## (`apply_event`) par les MÊMES signaux et la MÊME API de lecture que le directeur. Le HUD (`debordement_hud.gd`), les
## Fanaux et le rideau des Brèches s'y branchent sans changement. Rien n'est décidé ici : un envoi demandé part chez
## l'hôte (`request_send` → `remote.send_request("pvp_send")`), qui répond par `send_resolved`.
##
## Exemple (fait par `wave_manager.gd > _setup_versus_mirror`) :
##   var mirror := DebordementMirror.new()
##   arena.add_child(mirror)
##   mirror.setup(wave_manager, server, layout_node, 30.0)
##   mirror.apply_state(PvpStateCodec.decode(bytes))

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const PvpEconomy := preload("res://src/gameplay/pvp/pvp_economy.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const PvpStateCodec := preload("res://src/net/pvp_state_codec.gd")
const Director := preload("res://src/gameplay/pvp/debordement_director.gd")
const MinibossArrival := preload("res://src/vfx/pvp_miniboss_arrival.gd")
const FogCurseFx := preload("res://src/vfx/fog_curse_fx.gd")

signal breaches_changed(open: bool, warn: bool)
signal send_resolved(team: String, kind: String, ok: bool, reason: String)
signal send_launched(team: String, kind: String, units: int)
signal curse_changed(team: String, kind: String, active: bool, sender: String)
signal gift_resolved(team: String, outcome: Dictionary, exploded: bool)
signal sudden_death_started
signal decided(winner: String, reason: String)
## Reste du lot 8 chez l'invité (mêmes signaux que le directeur) : demande d'accord d'un allié, affixe d'un Champion,
## Rancune gagnée (lue dans les états), mini-boss annoncé.
signal send_pending_changed(team: String, pending: Dictionary)
signal send_affix_announced(team: String, kind: String, affix: String)
signal rancune_gained(team: String, amount: float)
signal miniboss_incoming(sender: String, target: String, pos: Vector3, delay_s: float)

## Événements ponctuels de l'hôte (`EventBatch.E_PVP_EVT`) et nombre d'arguments attendus.
const EVENTS := {"send_launched": 3, "send_resolved": 4, "curse_changed": 4, "gift_resolved": 4, "boss_appeared": 2,
	"boss_defeated": 3, "boss_withdrew": 0, "breach": 3, "send_pending": 7, "send_affix": 3, "miniboss_incoming": 5}
## Marge (s) après la fin annoncée d'une demande d'accord avant de l'oublier sans nouvelle de l'hôte.
const PENDING_GRACE_S := 1.0
## Sans événement daté en attente ni appliqué depuis ce délai (ms), la collision des Brèches suit l'état reçu (image
## complète d'une reconnexion, événement perdu avec la liaison).
const BREACH_STATE_AFTER_MS := 1500

## Annonce du boss commun : porte sa fiche comme le vrai boss (le HUD lit `boss.name`).
class BossCard extends Node:
	var boss := {}

## Boss commun vu de l'invité : mêmes signaux, `alive()` et `damage` que `centre_boss.gd` (le HUD les lit).
class CentreProxy extends Node:
	signal appeared(boss: Node, slot: int)
	signal defeated(winner: String, damage: Dictionary, reward: Dictionary)
	signal withdrew
	var damage := {"rouge": 0.0, "bleu": 0.0}
	var live := false
	## Nœud du boss chez l'hôte seulement (les bots le visent) : toujours null chez l'invité.
	var boss: Node3D = null

	func alive() -> bool:
		return live

var wave_manager: Node
var server: Node
var layout_node: Node
var deb: Dictionary = {}
var layout: Dictionary = {}
var waves_cfg: Dictionary = {}
var half := 30.0
## Session réseau de l'invité (`send_request`) ; null dans un test sans réseau.
var remote: Object
var local_team := "rouge"
var sudden := false
var winner := ""
var finished := false
var centre_boss: Node
## Dernier état reçu (forme de `PvpStateCodec.blank`).
var state := PvpStateCodec.blank()
## États reçus (mesure et tests).
var states_applied := 0
## Heure locale (ms) du dernier état : le chrono avance seul entre deux envois, de `CLOCK_RUN_MAX_S` au plus.
var _state_ms := -1
## Changements de Brèche annoncés, pas encore atteints : [tick de l'hôte, ouverte, annonce], par tick croissant.
var _breach_plan: Array = []
## Dernière collision posée [ouverte, annonce], heure locale (ms) de la dernière annonce ou pose, et tick de l'hôte du
## dernier changement daté appliqué (−1 : aucun ; mesure et tests).
var _breach_set: Array = [false, false]
var _breach_ms := -100000
var breach_applied_tick := -1
## Envoi en attente d'accord, par équipe (forme de `debordement_director.gd > pending_send`), donné par l'hôte.
var _pending := {}
## Rancune de chaque équipe au dernier état (gains rejoués par `rancune_gained`) ; vide avant le premier état.
var _rancune_seen := {}
const CLOCK_RUN_MAX_S := 3.0


## Branche le miroir sur l'arène de l'invité (mêmes paramètres que `debordement_director.gd > setup`).
func setup(p_wave_manager: Node, p_server: Node, p_layout_node: Node, p_half: float) -> void:
	wave_manager = p_wave_manager
	server = p_server
	layout_node = p_layout_node
	half = p_half
	name = "DebordementMirror"
	process_physics_priority = -50   # avant les héros : la collision d'un tick est posée avant leur pas
	add_to_group("pvp_director")
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	deb = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	layout = GameData.get_domain("arena_debordement").get("layout", {})
	waves_cfg = GameData.get_domain("arena_waves")
	centre_boss = CentreProxy.new()
	centre_boss.name = "CentreBoss"
	add_child(centre_boss)
	for team: String in Rules.TEAMS:
		var f := fanal(team)
		if f != null:
			f.set("clock", clock)
			f.set("breach_open", breach_open)


func _exit_tree() -> void:
	PvpHeroCombat.reset_match_state()


## État de l'hôte reçu (forme de `PvpStateCodec.blank` ; {} ignoré) : Fanaux, Brèches, mort subite, fin.
func apply_state(s: Dictionary) -> void:
	if s.is_empty() or not s.has("teams"):
		return
	var was_open := breach_open()
	var was_warn := bool(state.get("breach_warn", false))
	state = s
	states_applied += 1
	_state_ms = Time.get_ticks_msec()
	for team: String in Rules.TEAMS:
		var f := fanal(team)
		var t: Dictionary = (s["teams"] as Dictionary).get(team, {})
		if is_instance_valid(f) and float(t.get("hp_max", 0.0)) > 0.0:
			f.set("max_health", float(t["hp_max"]))
			f.set("health", float(t["hp"]))
			f.set("is_dead", float(t["hp"]) <= 0.0)
			if f.has_method("set_pressure"):
				f.call("set_pressure", pressure(team))
	var boss: Dictionary = s.get("boss", {})
	centre_boss.set("live", bool(boss.get("alive", false)))
	centre_boss.set("damage", (boss.get("damage", {}) as Dictionary).duplicate())
	# Collision des portails : basculée par les événements datés (`tick_breaches`), au tick de la prédiction. L'état,
	# en retard, ne la pose que s'il n'y a pas d'événement daté récent (reconnexion, test sans hôte daté).
	if _breach_plan.is_empty() and Time.get_ticks_msec() - _breach_ms >= BREACH_STATE_AFTER_MS \
			and [breach_open(), bool(s["breach_warn"])] != _breach_set:
		_set_breaches(breach_open(), bool(s["breach_warn"]))
	if breach_open() != was_open or bool(s["breach_warn"]) != was_warn:
		breaches_changed.emit(breach_open(), bool(s["breach_warn"]))
		if breach_open():
			Audio.play("gate_open")
		elif bool(s["breach_warn"]):
			Audio.play("gate_announce")
	if bool(s["sudden"]) and not sudden:
		sudden = true
		sudden_death_started.emit()
	if bool(s["finished"]) and not finished:
		finished = true
		winner = str(s["winner"])
		decided.emit(winner, str(s["reason"]))
	_watch_rancune()
	_apply_curse_view()
	_sync_heavy()


## Événement ponctuel de l'hôte (`EVENTS`) : rejoué par le signal du même nom. Forme inconnue : ignoré.
func apply_event(kind: String, args: Array) -> void:
	if not EVENTS.has(kind) or args.size() != int(EVENTS[kind]):
		return
	match kind:
		"send_launched":
			send_launched.emit(str(args[0]), str(args[1]), int(args[2]))
		"send_resolved":
			send_resolved.emit(str(args[0]), str(args[1]), bool(args[2]), str(args[3]))
		"curse_changed":
			curse_changed.emit(str(args[0]), str(args[1]), bool(args[2]), str(args[3]))
		"gift_resolved":
			var outcome := {}
			if str(args[1]) != "":
				outcome[str(args[1])] = int(args[2])
			gift_resolved.emit(str(args[0]), outcome, bool(args[3]))
		"boss_appeared":
			var card := BossCard.new()
			card.boss = {"name": str(args[0])}
			centre_boss.set("live", true)
			centre_boss.emit_signal("appeared", card, int(args[1]))
			card.free()
		"boss_defeated":
			centre_boss.set("live", false)
			centre_boss.emit_signal("defeated", str(args[0]), (centre_boss.get("damage") as Dictionary).duplicate(),
				{"rancune": float(args[1]), "repair": float(args[2])})
		"boss_withdrew":
			centre_boss.set("live", false)
			centre_boss.emit_signal("withdrew")
		"breach":
			plan_breach(bool(args[0]), bool(args[1]), int(args[2]))
		"send_pending":
			var team := str(args[0])
			if str(args[1]) == "":
				_pending.erase(team)
				send_pending_changed.emit(team, {})
			else:
				var p := {"kind": str(args[1]), "affix": str(args[2]), "by": int(args[3]), "price": float(args[4]),
					"asked_at": float(args[5]), "until": float(args[6])}
				_pending[team] = p
				send_pending_changed.emit(team, p.duplicate())
		"send_affix":
			send_affix_announced.emit(str(args[0]), str(args[1]), str(args[2]))
		"miniboss_incoming":
			_announce_miniboss(str(args[0]), str(args[1]), Vector3(float(args[2]), 0.0, float(args[3])), float(args[4]))
	if kind == "curse_changed" and str(args[1]) == "curse_heavy":
		_set_team_heavy(str(args[0]), bool(args[2]))   # tout de suite, sans attendre l'état suivant


# --- Brèches datées (lot 10, juge P0-2) -------------------------------------------------------------

## Changement de Brèche annoncé par l'hôte : `open` / `warn` prennent effet au tick `host_tick` de l'hôte. Gardé dans
## l'ordre des ticks, puis appliqué par `tick_breaches` quand la prédiction du héros local atteint ce tick : la
## collision du portail change au même tick de simulation chez l'invité et chez l'hôte.
func plan_breach(open: bool, warn: bool, host_tick: int) -> void:
	# une annonce remplace celles qu'elle précède ou égale (changement arrivé plus tôt que prévu chez l'hôte)
	_breach_plan = _breach_plan.filter(func(e: Array) -> bool: return int(e[0]) < host_tick)
	_breach_plan.append([host_tick, open, warn])
	_breach_ms = Time.get_ticks_msec()


## Applique les changements de Brèche dont le tick est atteint. `host_tick` : tick de l'hôte que simule en ce moment
## le héros local (prédit : en avance sur les instantanés). Renvoie le nombre de changements appliqués.
func tick_breaches(host_tick: float) -> int:
	var done := 0
	while not _breach_plan.is_empty() and float(_breach_plan[0][0]) <= host_tick:
		var e: Array = _breach_plan.pop_front()
		_set_breaches(bool(e[1]), bool(e[2]))
		breach_applied_tick = int(e[0])
		done += 1
	return done


func _set_breaches(open: bool, warn: bool) -> void:
	_breach_set = [open, warn]
	_breach_ms = Time.get_ticks_msec()
	if layout_node != null and layout_node.has_method("set_breaches"):
		layout_node.call("set_breaches", open, warn)
	PvpHeroCombat.duels_open = open


func _physics_process(_delta: float) -> void:
	if _breach_plan.is_empty() or remote == null or not remote.has_method("predicted_host_tick"):
		return
	tick_breaches(float(remote.call("predicted_host_tick")))


# --- API de lecture du directeur -------------------------------------------------------------------

## Horloge du mode (s) : celle de l'hôte, avancée localement entre deux états.
func clock() -> float:
	return float(state["clock"]) + _since_state()


func _since_state() -> float:
	if _state_ms < 0 or finished:
		return 0.0
	return clampf(float(Time.get_ticks_msec() - _state_ms) / 1000.0, 0.0, CLOCK_RUN_MAX_S)


func fanal(team: String) -> Node:
	if layout_node == null:
		return null
	return (layout_node.get("fanaux") as Dictionary).get(team) as Node


func breach_open() -> bool:
	return bool(state.get("breach_open", false))


func breach_seconds_left() -> float:
	return maxf(0.0, float(state["breach_left"]) - _since_state())


func next_breach_has_boss() -> int:
	return -1 if breach_open() else int(state["next_boss"])


func rancune(team: String) -> float:
	return float(_team(team).get("rancune", 0.0))


func local_team_now() -> String:
	if is_instance_valid(server):
		for h: Variant in server.call("heroes"):
			if is_instance_valid(h) and bool((h as Node).get("is_local")) and team_of(h) != "":
				return team_of(h)
	return local_team


func team_color(team: String) -> String:
	var colors: Dictionary = deb.get("colors", {})
	return str(colors.get("ally", "#e8f6ff")) if team == local_team_now() else str(colors.get("enemy", "#ff6fd8"))


func apply_team_colors() -> void:
	for team: String in Rules.TEAMS:
		var f := fanal(team)
		if f != null:
			f.call("set_ring_color", Color(team_color(team)))


func send_color(sender: String) -> String:
	return team_color(sender)


static func team_of(node: Object) -> String:
	if node == null or not is_instance_valid(node):
		return ""
	var t: Variant = node.get("pvp_team")
	return str(t) if t != null else ""


func sudden_elapsed() -> float:
	if not sudden:
		return 0.0
	return maxf(0.0, clock() - float((deb.get("end", {}) as Dictionary).get("sudden_death_s", 1200.0)))


func overflow_threshold_now() -> float:
	return float(state["threshold"])


func weighted_alive(team: String) -> float:
	return float(_team(team).get("alive", 0.0))


func pressure(team: String) -> float:
	return Rules.pressure(weighted_alive(team), overflow_threshold_now())


func heroes_dueling() -> bool:
	return false


func gifts() -> Array:
	return []


## Envois du menu pour `team` : prix et unités calculés ici (mêmes données, vague de l'hôte), refus donnés par l'hôte.
func menu_entries(team: String) -> Array:
	var out: Array = []
	# au rythme des équipes : prix à la vague de la moitié visée, comme chez l'hôte
	var w := maxi(int((state.get("zone_waves", {}) as Dictionary).get(Rules.other(team), state["wave"])), 1)
	var reasons: Array = _team(team).get("menu", [])
	var i := 0
	for kind: Variant in deb.get("menu", []):
		var k := str(kind)
		var nature := Rules.send_nature(k, deb)
		if nature == "":
			continue
		var units := PvpEconomy.send_units(k, w, deb, waves_cfg) if (deb.get("send_units", {}) as Dictionary).has(k) \
			else (1 if nature == "monsters" else 0)
		var reason := str(reasons[i]) if i < reasons.size() else "unknown"
		var unlock: Dictionary = deb.get("send_unlock_s", {})
		out.append({"kind": k, "price": PvpEconomy.send_price(k, w, deb, waves_cfg), "units": units, "ok": reason == "",
			"reason": reason, "unlock_s": float(unlock.get("miniboss" if k == "miniboss" else ("champion" if k == "champion" else "small"), 0.0))})
		i += 1
	return out


## Demande d'envoi : transmise à l'hôte, qui décide pour l'équipe de CE joueur (jamais celle écrite ici) et répond par
## `send_resolved`. Renvoie {"ok": false, "reason": "pending"} : rien n'est décidé chez l'invité. Même signature que le
## directeur (le HUD passe l'emplacement du demandeur) ; l'hôte, lui, prend l'emplacement de la connexion.
func request_send(_team_name: String, kind: String, affix := "", _by_slot := 0) -> Dictionary:
	if finished or not (deb.get("menu", []) as Array).has(kind):
		return {"ok": false, "reason": "unknown"}
	if remote != null and remote.has_method("send_request"):
		remote.call("send_request", "pvp_send", {"kind": kind, "affix": affix})
	return {"ok": false, "reason": "pending"}


## Envoi en attente d'accord pour `team` ({} si aucun), tel que l'hôte l'a annoncé ; tombe seul après sa fenêtre
## (`until`) si l'annonce de fin s'est perdue avec la liaison.
func pending_send(team: String) -> Dictionary:
	var p: Dictionary = _pending.get(team, {})
	if not p.is_empty() and clock() > float(p["until"]) + PENDING_GRACE_S:
		_pending.erase(team)
		send_pending_changed.emit(team, {})
		return {}
	return p.duplicate()


## Accord d'un allié à l'envoi en attente de `team` : transmis à l'hôte, qui le juge pour l'équipe et l'emplacement de
## CETTE connexion (jamais ceux écrits ici). Même réponse que le directeur quand rien n'attend ou que le demandeur se
## confirme lui-même ; sinon {"ok": false, "reason": "pending"} (l'hôte répond par `send_launched` ou un refus).
func confirm_send(team: String, by_slot := 0) -> Dictionary:
	var p := pending_send(team)
	if p.is_empty():
		return {"ok": false, "reason": "none"}
	if by_slot != 0 and by_slot == int(p["by"]):
		return {"ok": false, "reason": "self"}
	if remote != null and remote.has_method("send_request"):
		remote.call("send_request", "pvp_confirm", {})
	return {"ok": false, "reason": "pending"}


## Vrai pendant l'annonce d'une Brèche (avant son ouverture), comme `debordement_director.gd > breach_warn`.
func breach_warn() -> bool:
	return bool(state.get("breach_warn", false))


## Couleurs de la barre de vie d'un monstre répliqué : même calcul que le directeur (`Rules.enemy_bar_colors`).
func enemy_bar_colors(sender: String) -> Dictionary:
	return Rules.enemy_bar_colors(deb, team_color(sender) if sender != "" else "")


func curse_active(team: String, kind: String) -> bool:
	return (_team(team).get("curses", {}) as Dictionary).has(kind)


func curse_seconds_left(team: String, kind: String) -> float:
	return maxf(0.0, float((_team(team).get("curses", {}) as Dictionary).get(kind, 0.0)) - _since_state())


func _team(team: String) -> Dictionary:
	return (state["teams"] as Dictionary).get(team, {})


## Brouillard : la Nuit néon s'abat sur l'écran de ce poste quand SON équipe est maudite.
func _apply_curse_view() -> void:
	if not is_inside_tree():
		return
	var on := curse_active(local_team_now(), "curse_fog")
	for n: Node in get_tree().get_nodes_in_group("neon_night"):
		n.call("set_forced", on)
	# Bancs de brume autour du joueur maudit (`fog_curse_fx.gd`), comme chez l'hôte
	var fogs := get_tree().get_nodes_in_group("pvp_fog_fx")
	if on and fogs.is_empty():
		var hero := _local_hero()
		if hero != null:
			var fog := FogCurseFx.new()
			fog.set("cfg", ((deb.get("curses", {}) as Dictionary).get("curse_fog", {}) as Dictionary).get("look", {}))
			fog.set("target", hero)
			(get_parent() if get_parent() != null else self).add_child(fog)
	elif not on:
		for f: Node in fogs:
			f.call("dissipate")


## Héros du joueur de ce poste (null s'il n'y en a pas).
func _local_hero() -> Node3D:
	if is_instance_valid(server):
		for h: Variant in server.call("heroes"):
			if is_instance_valid(h) and bool((h as Node).get("is_local")):
				return h as Node3D
	return null


## Rancune gagnée depuis le dernier état (dépense exclue) : rejouée par `rancune_gained`, comme le directeur le fait à
## chaque tick chez l'hôte (le HUD en tire le « +N »). Rien au premier état (pas de gain inventé au départ).
func _watch_rancune() -> void:
	for team: String in Rules.TEAMS:
		var now := rancune(team)
		if _rancune_seen.has(team) and now > float(_rancune_seen[team]) + 0.001:
			rancune_gained.emit(team, now - float(_rancune_seen[team]))
		_rancune_seen[team] = now


## Chair lourde : chaînes sur chaque héros de l'équipe maudite, et saut et dash réduits sur le héros PRÉDIT de ce poste
## (sinon l'hôte le corrige à chaque saut). Suit l'état reçu (reconnexion, réapparition).
func _sync_heavy() -> void:
	for team: String in Rules.TEAMS:
		_set_team_heavy(team, curse_active(team, "curse_heavy"))


func _set_team_heavy(team: String, on: bool) -> void:
	if not is_instance_valid(server):
		return
	for h: Variant in server.call("heroes"):
		if is_instance_valid(h) and team_of(h) == team:
			Director.set_heavy(h, on, deb, Color(send_color(Rules.other(team))), bool((h as Node).get("is_local")))


## Mini-boss annoncé par l'hôte : bandeau du HUD (signal) et, au point de sortie, le même faisceau à la couleur de
## l'envoyeur pendant tout le délai (`pvp_miniboss_arrival.gd`, présentation seule).
func _announce_miniboss(sender: String, target: String, pos: Vector3, delay_s: float) -> void:
	miniboss_incoming.emit(sender, target, pos, delay_s)
	var parent := get_parent() if get_parent() != null else self
	if not parent.is_inside_tree():
		return
	var fx := MinibossArrival.new()
	fx.call("configure", deb.get("miniboss_arrival", {}), Color(send_color(sender)), maxf(delay_s, 0.1))
	parent.add_child(fx)
	fx.global_position = Vector3(pos.x, 0.0, pos.z)
