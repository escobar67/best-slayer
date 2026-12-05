extends VBoxContainer
## Salon réseau du menu principal (plan multijoueur E10a, E23) : « Héberger une coop » ouvre le salon de l'hôte, qui
## voit les joueurs connectés (couleur de joueur L5, héros, prêt ou non), choisit le mode et la difficulté, et lance
## quand tous ses invités sont prêts ; « Rejoindre… » demande l'adresse de l'hôte, puis l'invité choisit son héros et se
## dit prêt. Un même héros peut être pris par plusieurs joueurs (GDD Multijoueur PVE, règle 1). L'hôte voit aussi les
## adresses à donner à ses amis (réseau local, réseau privé Tailscale / ZeroTier, adresse publique si l'ouverture
## automatique du port l'a trouvée). Affiche enfin le message laissé par une session fermée de force.
## Affichage seulement (règle UI) : chaque action est une demande à NetSession ; tous les textes passent par
## `assets/i18n/fr.po` (clés « net.* ») ; tout se fait au clavier et à la manette (focus, gauche / droite pour changer
## de héros, de mode ou de difficulté, Échap / B pour fermer).

signal closed

const NetSession := preload("res://src/net/net_session.gd")
const Handshake := preload("res://src/net/handshake.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const DirectLobby := preload("res://src/net/direct_lobby.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const PlayerColors := preload("res://src/core/player_colors.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const LobbyScreen := preload("res://src/ui/lobby_select_screen.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")

## Session suivie (créée à la racine à l'ouverture ; les tests peuvent en poser une).
var session: Node
## "host", "join" ou "notice".
var view := ""
## Adresses de ce PC (IP.get_local_addresses() à l'ouverture du salon de l'hôte ; un test ou une capture peut les poser).
var local_addresses: Array = []
## Salon rouvert après une partie en ligne (`open_lobby`) : l'hôte voit aussi le message de retour.
var _back_in_lobby := false
var _title: Label
var _status: Label
var _share: Label
var _players: Label
var _rows: VBoxContainer
var _options: Label
var _address: LineEdit
var _connect_button: Button
var _hero_button: Button
var _ready_button: Button
var _mode_button: Button
var _difficulty_button: Button
var _map_button: Button
var _start_button: Button
var _cancel_button: Button
## Écran de sélection plein cadre (sur un poste avec écran seulement ; sans écran, le salon ci-dessous reste le seul).
var _screen: Node
## Ce panneau a été caché parce que l'écran de sélection le remplace : il se réaffiche quand l'écran se ferme.
var _hidden_by_screen := false


func _ready() -> void:
	add_theme_constant_override("separation", 10)
	custom_minimum_size = Vector2(620, 0)
	_title = _label("", 40)
	_title.theme_type_variation = &"HeaderLabel"
	add_child(_title)
	_status = _label("", 19)
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_status.name = "Status"
	add_child(_status)
	_share = _label("", 17)
	_share.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_share.name = "Share"
	_share.add_theme_color_override("font_color", Color(0.95, 0.85, 0.6))
	add_child(_share)
	_players = _label("", 19)
	_players.name = "Players"
	add_child(_players)
	_rows = VBoxContainer.new()
	_rows.name = "PlayerRows"
	_rows.add_theme_constant_override("separation", 2)
	add_child(_rows)
	_options = _label("", 17)
	_options.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART   # mode, difficulté et carte : la ligne peut être longue
	_options.custom_minimum_size = Vector2(620, 0)
	_options.name = "Options"
	add_child(_options)
	_address = LineEdit.new()
	_address.name = "Address"
	_address.placeholder_text = tr("net.address_hint")
	_address.custom_minimum_size = Vector2(620, 46)
	_address.add_theme_font_size_override("font_size", 19)
	_address.text_submitted.connect(func(_t: String) -> void: _on_connect())
	add_child(_address)
	_connect_button = _button(tr("net.connect"), _on_connect)
	_connect_button.name = "ConnectButton"
	_hero_button = _cycler(_cycle_hero)
	_hero_button.name = "HeroButton"
	_ready_button = _button("", _toggle_ready)
	_ready_button.name = "ReadyButton"
	_mode_button = _cycler(_cycle_mode)
	_mode_button.name = "ModeButton"
	_difficulty_button = _cycler(_cycle_difficulty)
	_difficulty_button.name = "DifficultyButton"
	_map_button = _cycler(_cycle_map)
	_map_button.name = "MapButton"
	_start_button = _button("", _on_start)
	_start_button.name = "StartButton"
	_cancel_button = _button(tr("net.cancel"), cancel)
	_cancel_button.name = "CancelButton"
	visible = false


## Ouvre le salon de l'hôte (ouvre le port de net.json) avec le héros, le mode et la difficulté choisis au menu.
func open_host(mode: String = "tranche") -> void:
	_bind(NetSession.ensure(get_tree()))
	view = "host"
	_back_in_lobby = false
	if local_addresses.is_empty():
		local_addresses = Array(IP.get_local_addresses())
	if not bool(session.call("is_online")):
		session.call("host", 0, str(MatchSettings.hero))
	var difficulty := DifficultyRules.resolve(GameData.get_domain("arena_waves"), str(MatchSettings.difficulty))
	# Carte choisie au menu si elle est jouable en ligne, sinon la carte par défaut (`MapCatalog.online_id`)
	var map := MapCatalog.online_id(GameData.get_domain("arena_maps"), str(MatchSettings.map))
	session.call("set_lobby_options", mode if LaunchModel.MODES.has(mode) else "tranche", difficulty, map)
	_refresh()
	visible = true
	_update_screen()
	_start_button.grab_focus.call_deferred()


## Rouvre le salon de la session `s`, restée ouverte après une partie en ligne (« Rejouer ensemble », retour du test du
## 2026-11-22) : mêmes joueurs, chacun se remet prêt ; l'hôte garde son mode et sa difficulté.
func open_lobby(s: Node) -> void:
	_bind(s)
	view = "host" if bool(s.call("is_host")) else "join"
	_back_in_lobby = true
	if view == "host" and local_addresses.is_empty():
		local_addresses = Array(IP.get_local_addresses())
	_status.text = tr("net.status.back_in_lobby")
	_refresh()
	visible = true
	_update_screen()
	(_start_button if view == "host" else _ready_button).grab_focus.call_deferred()


## Ouvre l'écran « Rejoindre » (adresse de l'hôte).
func open_join() -> void:
	view = "join"
	_back_in_lobby = false
	_status.text = ""
	_refresh()
	visible = true
	_address.grab_focus.call_deferred()


## Affiche le message d'une session fermée de force (`NetSession.take_notice()`), avec seulement « Retour ».
func show_notice(n: Dictionary) -> void:
	view = "notice"
	_status.text = notice_text(n, tr)
	_refresh()
	visible = true
	_cancel_button.grab_focus.call_deferred()


## Texte d'un message de session (`{"code", "args"}`) ; `translate` : `tr`. Fonction pure (hors `translate`).
static func notice_text(n: Dictionary, translate: Callable) -> String:
	var code := str(n.get("code", ""))
	var args: Array = n.get("args", [])
	if code == "refused" and args.size() >= 3:
		return refusal_text(str(args[0]), str(args[1]), str(args[2]), translate)
	if code == "host_left" and args.size() >= 3:   # en partie : bilan et gains de méta gardés (E27)
		return str(translate.call("net.notice.host_left_summary")).format({"wave": args[0], "kills": args[1],
			"pm": args[2]})
	if code == "match_over":
		var result := str(args[0]) if not args.is_empty() else ""
		return str(translate.call("net.notice.match_over")).format({"result": translate.call("net.result." + result)})
	return str(translate.call("net.notice." + code))


## Texte d'un refus de la poignée de main (motif `code`, valeurs de l'invité et de l'hôte).
static func refusal_text(code: String, guest: String, host: String, translate: Callable) -> String:
	return str(translate.call(Handshake.reason_key(code))).format({"guest": guest, "host": host})


## Texte « à donner à tes amis » : adresses partageables de `addresses` (avec le port `port`), puis l'adresse publique
## `public` si elle est connue ; `translate` : `tr`. Vide sans aucune adresse. Pure (hors `translate`).
static func share_text(addresses: Array, port: int, public: String, translate: Callable) -> String:
	var parts: Array[String] = []
	for a: String in DirectLobby.shareable_addresses(addresses):
		if DirectLobby.ipv4_kind(a) == "cgnat":
			parts.append(str(translate.call("net.lobby.tunnel")).format({"address": "%s:%d" % [a, port]}))
		else:
			parts.append("%s:%d" % [a, port])
	if public != "":
		parts.append(str(translate.call("net.lobby.public")).format({"address": "%s:%d" % [public, port]}))
	if parts.is_empty():
		return str(translate.call("net.lobby.share_none"))
	return str(translate.call("net.lobby.share")).format({"addresses": "  ·  ".join(parts)})


## Ferme le panneau ; quitte la session si elle n'a pas encore lancé de partie.
func cancel() -> void:
	_back_in_lobby = false
	_hidden_by_screen = false
	if _screen != null:
		_screen.call("set_shown", false)
	if session != null and is_instance_valid(session) and bool(session.call("is_online")):
		session.call("leave")
	visible = false
	view = ""
	closed.emit()


func _unhandled_input(event: InputEvent) -> void:
	if visible and event.is_action_pressed("ui_cancel"):
		cancel()
		get_viewport().set_input_as_handled()


func _bind(s: Node) -> void:
	if session == s:
		return
	session = s
	for pair in [["lobby_changed", _refresh], ["state_changed", _on_state], ["accepted", _on_accepted],
			["refused", _on_refused], ["failed", _on_failed]]:
		if not s.is_connected(pair[0], pair[1]):
			s.connect(pair[0], pair[1])


func _online() -> bool:
	return session != null and is_instance_valid(session) and bool(session.call("is_online"))


func _state() -> int:
	return int(session.get("state")) if _online() else NetSession.State.OFFLINE


func _my_slot() -> int:
	return 1 if view == "host" else int(session.get("my_slot")) if _online() else 0


func _my_hero() -> String:
	return str((session.call("my_choice") as Dictionary)["hero_id"]) if _online() else str(MatchSettings.hero)


func _me_ready() -> bool:
	return _online() and bool((session.call("my_choice") as Dictionary)["ready"])


func _in_lobby() -> bool:
	var st := _state()
	return (view == "host" and st == NetSession.State.HOSTING) or (view == "join" and st == NetSession.State.LOBBY)


func _on_connect() -> void:
	_bind(NetSession.ensure(get_tree()))
	if bool(session.call("is_online")):
		return
	if int(session.call("join", _address.text)) == OK:
		_status.text = tr("net.status.connecting").format({"address": _address.text.strip_edges()})
	_refresh()


func _on_start() -> void:
	if session != null and bool(session.call("is_host")) and bool(session.call("all_guests_ready")):
		var opts: Dictionary = session.get("lobby_options")
		session.call("start_match", str(opts["mode"]), str(opts["difficulty"]))


## Héros suivant (`step` = 1) ou précédent (−1) de la liste : demandé à la session.
func _cycle_hero(step: int) -> void:
	if not _in_lobby():
		return
	var i := Roster.IDS.find(_my_hero())
	session.call("choose_hero", Roster.IDS[posmod(i + step, Roster.IDS.size())])


func _toggle_ready() -> void:
	if view == "join" and _in_lobby():
		session.call("set_ready", not _me_ready())


func _cycle_mode(step: int) -> void:
	if view != "host" or not _in_lobby():
		return
	var opts: Dictionary = session.get("lobby_options")
	var modes := LaunchModel.MODES.keys()
	var next: String = modes[posmod(modes.find(str(opts["mode"])) + step, modes.size())]
	session.call("set_lobby_options", next, str(opts["difficulty"]))


func _cycle_difficulty(step: int) -> void:
	if view != "host" or not _in_lobby():
		return
	var opts: Dictionary = session.get("lobby_options")
	var ids := DifficultyRules.ids(GameData.get_domain("arena_waves"))
	var next := ids[posmod(ids.find(str(opts["difficulty"])) + step, ids.size())]
	session.call("set_lobby_options", str(opts["mode"]), next)


## Carte suivante (`step` = 1) ou précédente (−1) parmi celles jouables en ligne (hôte, au salon).
func _cycle_map(step: int) -> void:
	if view != "host" or not _in_lobby():
		return
	var opts: Dictionary = session.get("lobby_options")
	var ids := NetSession.online_maps(GameData.get_domain("arena_maps"))
	if ids.is_empty():
		return
	var next := ids[posmod(ids.find(str(opts.get("map", ""))) + step, ids.size())]
	session.call("set_lobby_options", str(opts["mode"]), str(opts["difficulty"]), next)


## Nom affiché d'une carte : « Cour des Astres · nuit » (`map.button`, comme l'écran de lancement).
static func map_label(maps: Dictionary, id: String, translate: Callable) -> String:
	var m := MapCatalog.entry(maps, id)
	if not m.has("time_key"):
		return str(translate.call(str(m.get("label_key", id))))
	return str(translate.call("map.button")) % [translate.call(str(m.get("label_key", id))), translate.call(str(m["time_key"]))]


func _on_state(_s: int) -> void:
	_refresh()


func _on_accepted(slot: int) -> void:
	_status.text = tr("net.status.accepted").format({"slot": slot})
	_refresh()
	_hero_button.grab_focus.call_deferred()


func _on_refused(code: String, guest: String, host: String) -> void:
	NetSession.take_notice()   # affiché ici : pas une seconde fois au prochain retour au menu
	_status.text = refusal_text(code, guest, host, tr)
	_refresh()


func _on_failed(code: String) -> void:
	NetSession.take_notice()
	_status.text = tr("net.fail." + code)
	_refresh()


func _refresh() -> void:
	if _title == null:
		return
	var online := _online()
	var st := _state()
	var in_lobby := _in_lobby()
	var players: Array = session.call("lobby_players") if online else []
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var opts: Dictionary = session.get("lobby_options") if online else {"mode": "tranche", "difficulty": "normal", "map": "cour"}
	var mode_label: String = LaunchModel.MODES.get(str(opts["mode"]), str(opts["mode"]))
	var difficulty_label := str(DifficultyRules.level(waves, str(opts["difficulty"])).get("label", opts["difficulty"]))
	var map_text := map_label(GameData.get_domain("arena_maps"), str(opts.get("map", "")), tr)
	_title.text = tr("net.host_title") if view == "host" else (tr("net.join_title") if view == "join" else tr("net.notice_title"))
	# Joueurs : résumé, puis une ligne par joueur à sa couleur
	var max_players := int((session.get("config") as Dictionary).get("max_players", 4)) if online else 4
	_players.text = tr("net.lobby.players").format({"count": players.size(), "max": max_players})
	_players.visible = not players.is_empty()
	_fill_rows(players, waves)
	_options.text = tr("net.lobby.options").format({"mode": mode_label, "difficulty": difficulty_label, "map": map_text})
	_options.visible = view == "join" and online and not players.is_empty()
	# Rejoindre
	_address.visible = view == "join" and (st == NetSession.State.OFFLINE or st == NetSession.State.JOINING)
	_address.editable = not online
	_connect_button.visible = view == "join" and not online
	# Salon : héros (hôte et invité), prêt (invité), mode, difficulté et lancement (hôte)
	_hero_button.visible = in_lobby
	_hero_button.text = tr("net.lobby.hero").format({"hero": Roster.data(_my_hero()).get("name", _my_hero())})
	_ready_button.visible = view == "join" and in_lobby
	_ready_button.text = tr("net.lobby.unready") if _me_ready() else tr("net.lobby.ready")
	_mode_button.visible = view == "host"
	_mode_button.text = tr("net.mode").format({"mode": mode_label})
	_mode_button.disabled = not in_lobby
	_difficulty_button.visible = view == "host"
	_difficulty_button.text = tr("net.lobby.difficulty").format({"difficulty": difficulty_label})
	_difficulty_button.disabled = not in_lobby
	_map_button.visible = view == "host"
	_map_button.text = tr("net.lobby.map").format({"map": map_text})
	_map_button.disabled = not in_lobby
	_start_button.visible = view == "host"
	var all_ready := online and bool(session.call("all_guests_ready"))
	if all_ready or not in_lobby:
		_start_button.text = tr("net.start").format({"count": players.size()})
	else:
		var ready_count := players.filter(func(p: Dictionary) -> bool: return bool(session.call("is_ready", int(p["slot"]))))
		_start_button.text = tr("net.lobby.wait_ready").format({"ready": ready_count.size(), "count": players.size()})
	_start_button.disabled = not (in_lobby and all_ready)
	_cancel_button.text = tr("net.back") if view == "notice" else tr("net.cancel")
	# Messages
	_share.visible = view == "host" and in_lobby
	if _share.visible:
		var port := int((session.get("config") as Dictionary).get("port", 0))
		_share.text = share_text(local_addresses, port, str(session.get("public_address")), tr)
		var nat := str(session.get("nat_status"))
		if nat != "":
			_share.text += "\n" + tr("net.nat." + nat)
	if view == "host":
		if not online:
			_status.text = tr("net.status.host_failed")
		elif st == NetSession.State.HOSTING:
			_status.text = tr("net.host_info").format({"port": int((session.get("config") as Dictionary).get("port", 0))})
			if _back_in_lobby:
				_status.text = tr("net.status.back_in_lobby") + "\n" + _status.text
		elif st == NetSession.State.LOADING:
			_status.text = tr("net.status.loading")
	elif view == "join" and online and st == NetSession.State.LOADING:
		_status.text = tr("net.status.loading")
	_keep_focus()
	_update_screen()


## Une ligne par joueur : « J2 · Brèche · prêt · toi », à la couleur du joueur.
func _fill_rows(players: Array, waves: Dictionary) -> void:
	for c in _rows.get_children():
		_rows.remove_child(c)
		c.queue_free()
	for p: Dictionary in players:
		var slot := int(p["slot"])
		var state_key := "net.lobby.state.host" if slot == 1 else (
			"net.lobby.state.ready" if bool(session.call("is_ready", slot)) else "net.lobby.state.waiting")
		var text := tr("net.lobby.row").format({"slot": slot,
			"hero": Roster.data(str(p["hero_id"])).get("name", str(p["hero_id"])), "state": tr(state_key)})
		if slot == _my_slot():
			text += "  ·  " + tr("net.lobby.you")
		var row := _label(text, 19)
		row.name = "Player%d" % slot
		row.add_theme_color_override("font_color", PlayerColors.of(slot, waves))
		_rows.add_child(row)


## Le focus reste sur un bouton visible (manette) quand celui qui l'avait disparaît.
func _keep_focus() -> void:
	if not visible or not is_inside_tree():
		return
	var owner_control := get_viewport().gui_get_focus_owner()
	if owner_control != null and owner_control.is_visible_in_tree() and is_ancestor_of(owner_control):
		return
	for c: Control in [_start_button, _hero_button, _address, _cancel_button]:
		if c.visible:
			c.grab_focus.call_deferred()
			return


func _label(text: String, size: int) -> Label:
	var l := Label.new()
	l.text = text
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 4)
	return l


func _button(text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(620, 46)
	b.add_theme_font_size_override("font_size", 19)
	b.pressed.connect(action)
	add_child(b)
	return b


## Bouton à choix : appui ou droite → suivant, gauche → précédent (clavier et manette).
func _cycler(action: Callable) -> Button:
	var b := _button("", action.bind(1))
	b.gui_input.connect(func(event: InputEvent) -> void:
		if event.is_action_pressed("ui_left") or event.is_action_pressed("ui_right"):
			action.call(-1 if event.is_action_pressed("ui_left") else 1)
			b.accept_event())
	return b


# --- Écran de sélection plein cadre (coop) ----------------------------------------------------------------

## Données de l'écran de sélection : les joueurs, qui est verrouillé, mon héros et les textes du salon (les mêmes que
## ceux des boutons ci-dessus, pour ne dire qu'une fois chaque chose).
func screen_view() -> Dictionary:
	var online := _online()
	var players: Array = session.call("lobby_players") if online else []
	var ready_slots: Array = []
	for p: Dictionary in players:
		if bool(session.call("is_ready", int(p["slot"]))):
			ready_slots.append(int(p["slot"]))
	var is_host := view == "host"
	var opts: Dictionary = session.get("lobby_options") if online else {"mode": "tranche", "difficulty": "normal", "map": "cour"}
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var me_ready := _me_ready()
	return {
		"players": players,
		"max_players": int((session.get("config") as Dictionary).get("max_players", 4)) if online else 4,
		"ready_slots": ready_slots,
		"my_slot": _my_slot(),
		"my_hero": _my_hero(),
		"locked": view == "join" and me_ready,
		"is_host": is_host,
		"waves": waves,
		"action_text": _start_button.text if is_host else (tr("lobby.unlock") if me_ready else tr("lobby.lock")),
		"action_disabled": _start_button.disabled if is_host else false,
		"mode_text": _mode_button.text,
		"difficulty_text": _difficulty_button.text,
		"map_text": _map_button.text,
		"options_text": _options.text,
		"status_text": _share.text if is_host else _status.text,
	}


## Montre l'écran de sélection quand on est dans le salon (poste avec écran), le cache sinon. Il remplace ce panneau.
func _update_screen() -> void:
	var want := LoadingScreen.enabled() and view != "" and view != "notice" and _in_lobby()
	if want:
		if _screen == null:
			_screen = LobbyScreen.new()
			_screen.name = "LobbySelectScreen"
			add_child(_screen)
			_screen.connect("hero_picked", _on_screen_hero)
			_screen.connect("action_pressed", _on_screen_action)
			_screen.connect("mode_step", _cycle_mode)
			_screen.connect("difficulty_step", _cycle_difficulty)
			_screen.connect("map_step", _cycle_map)
			_screen.connect("leave_pressed", cancel)
		_screen.call("set_shown", true)
		_screen.call("apply", screen_view())
		if visible:
			_hidden_by_screen = true
			visible = false
	elif _screen != null:
		_screen.call("set_shown", false)
		if _hidden_by_screen:
			_hidden_by_screen = false
			visible = true


func _on_screen_hero(hero_id: String) -> void:
	if _in_lobby():
		session.call("choose_hero", hero_id)


func _on_screen_action() -> void:
	if view == "host":
		_on_start()
	else:
		_toggle_ready()
