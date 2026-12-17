extends RefCounted
## Salon et démarrage synchronisé (plan multijoueur E10a) : choix du héros, « prêt », options du salon, lancement de
## la partie par l'hôte (graine, mode, difficulté, carte), réglages de chacun, attente des invités, renvoi d'un
## invité muet.
## Sorti de `net_session.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24) : l'état (`lobby`,
## `lobby_ready`, `setup`, `_ready_slots`…) reste sur la session, lu et écrit ici par `_s` ; l'API publique
## (`choose_hero`, `set_ready`, `start_match`…) reste appelée sur la session, qui relaie.
##
## Exemple (fait par la session) :
##   var lobbying := NetLobby.new(session)
##   lobbying.start_match("tranche", "normal")

const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const Handshake := preload("res://src/net/handshake.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const Rng := preload("res://src/core/rng.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const SlotRegistry := preload("res://src/net/slot_registry.gd")

## Mode PvP proposé en ligne (lot 10 du plan PvP) et sa carte : imposée par le mode, absente des cartes de la coop.
const PVP_MODE := "debordement"
const PVP_MAP := "debordement"

## La session (`net_session.gd`, nœud `/root/NetSession`) : son état est lu et écrit ici.
var _s: Node


## Vrai si `mode` se joue en ligne : un mode de la coop (`LaunchModel.MODES`) ou le PvP Débordement. Pure.
static func online_mode(mode: String) -> bool:
	return LaunchModel.MODES.has(mode) or mode == PVP_MODE


## Joueurs d'une partie de Débordement : ceux du salon, puis un bot de l'hôte par emplacement libre jusqu'à
## `max_players` (héros pris à tour de rôle dans `bot_heroes`). Pure.
## Exemple : `with_bots([{slot 1}, {slot 2}], 4, ["breche"])` ajoute les emplacements 3 et 4 marqués `bot`.
static func with_bots(players: Array, max_players: int, bot_heroes: Array) -> Array:
	var out: Array = players.duplicate(true)
	var taken := {}
	for p: Dictionary in out:
		taken[int(p["slot"])] = true
	var n := 0
	for slot in range(1, max_players + 1):
		if not taken.has(slot) and not bot_heroes.is_empty():
			out.append({"slot": slot, "hero_id": str(bot_heroes[n % bot_heroes.size()]), "bot": true})
			n += 1
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a["slot"]) < int(b["slot"]))
	return out


func _init(session: Node = null) -> void:
	_s = session


func _lobby_info() -> Dictionary:
	var ready: Array = []
	for slot: int in _s.lobby_ready:
		if bool(_s.lobby_ready[slot]) and _s.lobby.has(slot):
			ready.append(slot)
	ready.sort()
	return {"players": _s.lobby_players(), "max": int(_s.config.get("max_players", 4)), "ready": ready,
		"mode": str(_s.lobby_options.get("mode", "tranche")), "difficulty": str(_s.lobby_options.get("difficulty", "normal")),
		"map": str(_s.lobby_options.get("map", "cour"))}


## Salon (plan multijoueur E23) : héros choisi par CE joueur (« fantassin », « breche »…). Un même héros peut être pris
## par plusieurs joueurs en PVE (GDD Multijoueur PVE, règle 1). Hôte : appliqué et diffusé ; invité : demandé à l'hôte,
## qui le diffuse. Renvoie faux hors salon ou pour un héros inconnu.
func choose_hero(hero_id: String) -> bool:
	if not Roster.IDS.has(hero_id):
		return false
	if _s.role == "host" and _s.state == _s.State.HOSTING:
		_s.lobby[SlotRegistry.HOST_SLOT] = {"hero_id": hero_id}
		_broadcast_lobby()
		return true
	if _s.role == "guest" and _s.state == _s.State.LOBBY and _s.lobby.has(_s.my_slot):
		_send_choice(hero_id, bool(my_choice()["ready"]))
		return true
	return false


## Salon, invité : « prêt » ou non (l'hôte lance quand tous ses invités le sont, `all_guests_ready`).
func set_ready(ready: bool) -> bool:
	if _s.role != "guest" or _s.state != _s.State.LOBBY or not _s.lobby.has(_s.my_slot):
		return false
	_send_choice(str(my_choice()["hero_id"]), ready)
	return true


## Salon : héros et « prêt » de CE poste ({"hero_id", "ready"}). L'invité voit son dernier choix envoyé, même avant que
## l'hôte l'ait diffusé (deux appuis rapides ne s'annulent pas).
func my_choice() -> Dictionary:
	var slot: int = SlotRegistry.HOST_SLOT if _s.role == "host" else _s.my_slot
	var listed := {"hero_id": str((_s.lobby.get(slot, {}) as Dictionary).get("hero_id", _s._settings_hero())),
		"ready": is_ready(slot)}
	if _s.role == "guest" and not _s._my_choice.is_empty():
		return _s._my_choice.duplicate()
	return listed


func _send_choice(hero_id: String, ready: bool) -> void:
	_s._my_choice = {"hero_id": hero_id, "ready": ready}
	_s._rpc_lobby_choice.rpc_id(1, hero_id, ready)


## Vrai si le joueur de `slot` est prêt (l'hôte l'est toujours : c'est lui qui lance).
func is_ready(slot: int) -> bool:
	return slot == SlotRegistry.HOST_SLOT or bool(_s.lobby_ready.get(slot, false))


## Salon, hôte : vrai si tous les invités du salon sont prêts (vrai sans invité : l'hôte peut lancer seul).
func all_guests_ready() -> bool:
	for slot: int in _s.lobby:
		if not is_ready(slot):
			return false
	return true


## Salon, hôte : mode (« tranche », « complete »), difficulté (`arena_waves.json > difficulties`) et carte
## (`arena_maps.json`, proposée en ligne : `online_maps`) de la partie, montrés aux invités. `map` vide : carte inchangée.
## Renvoie faux hors salon de l'hôte ou pour une valeur inconnue.
## Exemple : `session.set_lobby_options("complete", "difficile", "radome")`.
func set_lobby_options(mode: String, difficulty: String, map := "") -> bool:
	var next_map := map if map != "" else str(_s.lobby_options.get("map", "cour"))
	if mode == PVP_MODE:
		next_map = PVP_MAP   # Débordement : la carte est celle du mode
	elif next_map == PVP_MAP:
		next_map = str(GameData.get_domain("arena_maps").get("default", "cour"))
	if _s.role != "host" or _s.state != _s.State.HOSTING or not online_mode(mode) \
			or not DifficultyRules.ids(GameData.get_domain("arena_waves")).has(difficulty) \
			or not (mode == PVP_MODE or _s.online_maps(GameData.get_domain("arena_maps")).has(next_map)):
		return false
	_s.lobby_options = {"mode": mode, "difficulty": difficulty, "map": next_map}
	_broadcast_lobby()
	return true


func _broadcast_lobby() -> void:
	_s.lobby_changed.emit()
	if _s.role == "host" and _s._peer != null and not _s.multiplayer.get_peers().is_empty():
		_s._rpc_lobby.rpc(_lobby_info())


## Hôte : lance la partie (`mode`, `difficulty`, graine `seed_value`, 0 = tirée par l'hôte) pour le salon actuel.
## Plus personne ne peut se connecter ; chaque invité reçoit ses réglages, charge l'arène et répond « prêt ».
func start_match(mode: String, difficulty: String, seed_value := 0) -> Error:
	if _s.role != "host" or _s.state != _s.State.HOSTING:
		return ERR_UNAVAILABLE
	_s._post_match = false
	(_s.multiplayer as SceneMultiplayer).refuse_new_connections = true
	# Un invité accepté mais pas encore entré au salon (admission en cours) ne fera pas partie de cette partie
	for slot: int in _s.registry.call("guest_slots"):
		if not _s.lobby.has(slot):
			_kick(slot, Handshake.CODE_IN_PROGRESS)
	var players: Array = _s.lobby_players()
	if mode == PVP_MODE:   # Débordement : 2v2, les emplacements libres sont tenus par des bots de l'hôte (lot 10)
		players = with_bots(players, int(_s.config.get("max_players", 4)), _s.config.get("pvp_bot_heroes", []))
	_s.setup = {"seed": seed_value if seed_value != 0 else Rng.random_master_seed(), "mode": mode,
		"difficulty": difficulty, "players": players,
		# carte normalisée : celle que l'hôte chargera (`arena_path`) est exactement celle annoncée aux invités
		"map": PVP_MAP if mode == PVP_MODE else MapCatalog.online_id(GameData.get_domain("arena_maps"), str(_s.lobby_options.get("map", "")))}
	_s._ready_slots = {}
	_s._set_state(_s.State.LOADING)
	for slot: int in _s.registry.call("guest_slots"):
		var pid := int(_s.registry.call("peer_of", slot))
		_s.transport.call("configure_connection", _s._peer, pid, _s.config, true)   # l'invité va se figer en chargeant
		_s._rpc_setup.rpc_id(pid, _s.setup_for(_s.setup, slot))
	var deadline := Time.get_ticks_msec() + _ready_timeout_ms()
	_s._ready_hard_deadline_ms = Time.get_ticks_msec() + 2 * _ready_timeout_ms()
	_s._ready_deadlines = {}
	for slot: int in _s.registry.call("guest_slots"):
		_s._ready_deadlines[slot] = deadline
	_check_all_ready()
	return OK


func _apply_settings(players: Array, local_slot: int, mutators: String) -> void:
	var settings := _s.get_tree().root.get_node_or_null("MatchSettings")
	if settings == null:
		return
	settings.set("mode", str(_s.setup["mode"]))
	settings.set("difficulty", str(_s.setup["difficulty"]))
	settings.set("map", str(_s.setup.get("map", "cour")))
	settings.set("seed", int(_s.setup["seed"]))
	settings.set("mutators", mutators)
	settings.set("resume", {})
	for p: Dictionary in players:
		if int(p["slot"]) == local_slot:
			settings.set("hero", str(p["hero_id"]))
	# Les bots du Débordement ne sont pilotés que chez l'hôte ; chez l'invité, ce sont des répliques comme les autres
	settings.set("players", _s.match_players(players, local_slot, local_slot == SlotRegistry.HOST_SLOT))
	settings.set("team_mode", "pvp" if str(_s.setup["mode"]) == PVP_MODE else "coop")


func _check_all_ready() -> void:
	if _s.role != "host" or _s.state != _s.State.LOADING or _s._host_launched:
		return
	for slot: int in _s.registry.call("guest_slots"):
		if not _s._ready_slots.has(slot):
			return
	_launch_host_arena()


func _launch_host_arena() -> void:
	_s._host_launched = true
	var players: Array = []
	for p: Dictionary in _s.setup["players"]:
		if int(p["slot"]) == SlotRegistry.HOST_SLOT or _s._ready_slots.has(int(p["slot"])) or bool(p.get("bot", false)):
			players.append(p)
	_s.setup["players"] = players
	_apply_settings(players, SlotRegistry.HOST_SLOT, "auto")
	Rng.begin_match(int(_s.setup["seed"]))   # le relief de l'arène lit la graine à son chargement : le même que chez l'invité
	_s._expect_arena = true
	_s._load(_s.arena_path(str(_s.setup.get("map", ""))))


func _ready_timeout_ms() -> int:
	return int(float(_s.config.get("ready_timeout_s", 20.0)) * 1000.0)


## Renvoie l'invité de `slot` au menu (motif `code`) et libère son emplacement.
func _kick(slot: int, code: String) -> void:
	var pid := int(_s.registry.call("peer_of", slot))
	if pid > 0 and _s.multiplayer.get_peers().has(pid):
		_s._rpc_closed.rpc_id(pid, code)
	_s._cold_slots.erase(slot)
	_s._marks_sent.erase(slot)
	_s._resume._forget_slot(slot)
	_s.peer_left.emit(slot, code)
	if pid > 0:
		_s._disconnect_later(_s._peer, pid)


## L'invité ne joue pas la cinématique de l'hôte. Son signal local attend que
## l'écran de chargement libère l'arène, sans retenir la simulation réseau.
func _queue_guest_arrival(hero: Node3D) -> void:
	if not is_instance_valid(hero):
		return
	var screen: Node = LoadingScreen.current
	if is_instance_valid(screen):
		screen.tree_exited.connect(_play_guest_arrival.bind(hero), CONNECT_ONE_SHOT)
	else:
		_play_guest_arrival(hero)


func _play_guest_arrival(hero: Node3D) -> void:
	if _s.role == "guest" and _s.state == _s.State.RUNNING and not (_s._reconnecting or _s._awaiting_resume) \
			and is_instance_valid(hero) and hero == _s._local_hero and hero.is_inside_tree():
		Audio.play("hero_arrival", hero.global_position)


func _on_match_ended(outcome: int, result: String, reason: String) -> void:
	if _s.role != "host":
		return
	if is_instance_valid(_s.match_server):
		_s._ticking._send_world(int(_s.match_server.get("tick")))   # derniers événements (morts du boss…) avant la fin
	for slot: int in _s.registry.call("guest_slots"):
		var pid := int(_s.registry.call("peer_of", slot))
		if _s.multiplayer.get_peers().has(pid):
			var run: Dictionary = _s.match_server.call("meta_run", slot) if is_instance_valid(_s.match_server) \
				and _s.match_server.has_method("meta_run") else {}
			var info := {"outcome": outcome, "result": result, "reason": reason, "run": run}
			if is_instance_valid(_s.match_server) and str(_s.match_server.get("team_mode")) == "pvp" and result != "abandoned":
				# Débordement : l'équipe gagnante part telle quelle ; chaque invité en tire SON résultat (lot 10)
				info["pvp"] = {"winner": str(_s.match_server.get("pvp_winner")), "reason": str(_s.match_server.get("pvp_reason"))}
			_s._rpc_ended.rpc_id(pid, info)
	if _s.LOBBY_RESULTS.has(result):
		_s._back_to_lobby()   # « Rejouer ensemble » : même salon, mêmes joueurs (retour du test du 2026-11-22)
	else:
		_s.leave()   # abandon de l'hôte : la session se ferme


func _rpc_lobby(info: Dictionary) -> void:
	if _s.role != "guest" or not (info.get("players") is Array):
		return
	var max_players := int(_s.config.get("max_players", 4))
	var next := {}
	for p: Variant in info["players"]:
		if not (p is Dictionary and (p as Dictionary).get("slot") is int and (p as Dictionary).get("hero_id") is String):
			continue
		var slot := int(p["slot"])
		if slot >= 1 and slot <= max_players and Roster.IDS.has(str(p["hero_id"])) and next.size() < max_players:
			next[slot] = {"hero_id": str(p["hero_id"])}
	_s.lobby = next
	var ready := {}
	if info.get("ready") is Array:
		for slot: Variant in info["ready"]:
			if slot is int and next.has(slot):
				ready[slot] = true
	_s.lobby_ready = ready
	var mode: Variant = info.get("mode")
	var difficulty: Variant = info.get("difficulty")
	var map: Variant = info.get("map")
	if mode is String and online_mode(mode) and difficulty is String \
			and DifficultyRules.ids(GameData.get_domain("arena_waves")).has(difficulty) \
			and map is String and ((mode == PVP_MODE and map == PVP_MAP)
				or (mode != PVP_MODE and _s.online_maps(GameData.get_domain("arena_maps")).has(map))):
		_s.lobby_options = {"mode": mode, "difficulty": difficulty, "map": map}
	_s.lobby_changed.emit()


## Invité → hôte (salon, E23) : héros choisi et « prêt ». Héros inconnu ou hors salon : ignoré.
func _rpc_lobby_choice(hero_id: String, ready: bool) -> void:
	var slot: int = _s._verified_slot("reliable")
	if slot < 1 or _s.state != _s.State.HOSTING or not _s.lobby.has(slot) or not Roster.IDS.has(hero_id):
		return
	_s.lobby[slot] = {"hero_id": hero_id}
	_s.lobby_ready[slot] = ready
	_broadcast_lobby()


func _rpc_setup(data: Dictionary) -> void:
	if _s.role != "guest" or _s.state != _s.State.LOBBY:
		return
	var parsed: Dictionary = _s.parse_setup(data, _s.my_slot, int(_s.config.get("max_players", 4)), GameData.get_domain("arena_maps"))
	if parsed.is_empty():
		_s._drop_to_menu("bad_setup")
		return
	_s.setup = parsed
	_s._post_match = false
	_s.transport.call("configure_connection", _s._peer, 1, _s.config, true)   # l'hôte et ce poste vont se figer en chargeant
	_apply_settings(parsed["players"], _s.my_slot, "off")   # l'invité ne tire pas de mutateurs (flux de l'hôte)
	Rng.begin_match(int(parsed["seed"]))   # graine seulement : aucun flux de gameplay n'est tiré ici (ADR-0007)
	_s._set_state(_s.State.LOADING)
	# Plafond de l'hôte (2 × ready_timeout_s) + le chargement de sa propre arène (1 × ready_timeout_s) : au-delà, « go »
	# ne viendra plus
	_s._deadline_ms = Time.get_ticks_msec() + 3 * _ready_timeout_ms()
	_s._expect_arena = true
	_s._load(_s.arena_path(str(parsed["map"])))


func _rpc_ready() -> void:
	var slot: int = _s._verified_slot("reliable")
	if slot > 0 and _s.state == _s.State.RUNNING and _s._cold_slots.has(slot) \
			and int((_s._cold_slots[slot] as Dictionary)["pid"]) == _s.multiplayer.get_remote_sender_id():
		_s._resume._finish_cold_resume(slot)   # revenu après un redémarrage de son jeu : arène rechargée
		return
	if slot < 1 or _s.state != _s.State.LOADING:
		return
	_s._ready_slots[slot] = true
	_check_all_ready()


## Signe de vie d'un invité qui charge encore l'arène : son délai « prêt » repart de zéro, sans dépasser le plafond
## absolu du démarrage (2 × ready_timeout_s depuis le lancement : relecture sécurité SEC-004).
func _rpc_loading() -> void:
	var slot: int = _s._verified_slot("reliable")
	if slot < 1 or _s.state != _s.State.LOADING or _s._ready_slots.has(slot) or not _s._ready_deadlines.has(slot):
		return
	_s._ready_deadlines[slot] = mini(Time.get_ticks_msec() + _ready_timeout_ms(), _s._ready_hard_deadline_ms)


func _rpc_go(info: Dictionary) -> void:
	if _s.role != "guest" or _s.state != _s.State.LOADING:
		return
	var slots: Array = info.get("slots", []) if info.get("slots") is Array else []
	for h: Variant in _s._heroes.duplicate():
		if is_instance_valid(h) and not slots.has(int((h as Node).get("slot"))):
			_s._heroes.erase(h)   # invité renvoyé avant le départ : son héros n'est pas dans la partie
	if _s._world != null:
		_s._world.call("keep_heroes", slots)
	_s.transport.call("configure_connection", _s._peer, 1, _s.config, false)   # partie lancée : délais normaux
	if info.get("mutators") is Array and is_instance_valid(_s._guest_server) and _s._guest_server.has_method("adopt_mutators"):
		var ids: Array = []
		for id: Variant in info["mutators"]:
			if id is String:
				ids.append(id)
		_s._guest_server.call("adopt_mutators", ids)   # tirés par l'hôte : bandeau, Nuit Néon, fiche du héros
	if info.get("resume") is bool and bool(info["resume"]) and _s._cold_rejoin:
		# Retour après un redémarrage : objets, PV et jauge du héros repris de l'hôte, puis image complète. L'attente de
		# l'image a son échéance (sinon `_poll_reconnect` abandonnerait à la première image : échéance nulle).
		_s._resume._resume_profile()
		_s._awaiting_resume = true
		_s._reconnect_deadline_ms = Time.get_ticks_msec() + 2 * _ready_timeout_ms()
		if info.get("hero") is Dictionary and is_instance_valid(_s._local_hero) and _s._local_hero.has_method("load_state"):
			_s._local_hero.call("load_state", _s._hero_state_from(info["hero"]))
	_s._set_state(_s.State.RUNNING)
	_s._ticking._enable_prediction()
	if not _s._pending_snapshot.is_empty():
		_s._ticking._rpc_snapshot_now(_s._pending_snapshot)
		_s._pending_snapshot = PackedByteArray()
	_s._stats._start_running_tools()
	if info.get("resume", false) != true and not _s._cold_rejoin and slots.has(_s.my_slot):
		_queue_guest_arrival(_s._local_hero)
	_s.match_running.emit()
