extends VBoxContainer
## Salon réseau PROVISOIRE du menu principal (plan multijoueur E10a) : « Héberger une coop » ouvre le salon de l'hôte
## (port, joueurs connectés, mode, « Lancer la partie ») ; « Rejoindre… » demande l'adresse de l'hôte. Affiche aussi le
## message laissé par une session fermée de force (refus de version, hôte parti…).
## Affichage seulement (règle UI) : chaque action est une demande à NetSession ; tous les textes passent par
## `assets/i18n/fr.po` (clés « net.* ») ; tout se fait au clavier et à la manette (focus, Échap / B pour fermer).
## Le vrai salon (choix du héros par joueur, prêt, invitations Steam) viendra avec J2-J4.

signal closed

const NetSession := preload("res://src/net/net_session.gd")
const Handshake := preload("res://src/net/handshake.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

## Session suivie (créée à la racine à l'ouverture ; les tests peuvent en poser une).
var session: Node
## "host", "join" ou "notice".
var view := ""
var _mode := "tranche"
var _title: Label
var _status: Label
var _players: Label
var _address: LineEdit
var _connect_button: Button
var _mode_button: Button
var _start_button: Button
var _cancel_button: Button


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
	_players = _label("", 19)
	_players.name = "Players"
	add_child(_players)
	_address = LineEdit.new()
	_address.name = "Address"
	_address.placeholder_text = tr("net.address_hint")
	_address.custom_minimum_size = Vector2(620, 46)
	_address.add_theme_font_size_override("font_size", 19)
	_address.text_submitted.connect(func(_t: String) -> void: _on_connect())
	add_child(_address)
	_connect_button = _button(tr("net.connect"), _on_connect)
	_connect_button.name = "ConnectButton"
	_mode_button = _button("", _toggle_mode)
	_mode_button.name = "ModeButton"
	_start_button = _button("", _on_start)
	_start_button.name = "StartButton"
	_cancel_button = _button(tr("net.cancel"), cancel)
	_cancel_button.name = "CancelButton"
	visible = false


## Ouvre le salon de l'hôte (ouvre le port de net.json) avec le héros et le mode choisis au menu.
func open_host(mode: String = "tranche") -> void:
	_mode = mode if LaunchModel.MODES.has(mode) else "tranche"
	_bind(NetSession.ensure(get_tree()))
	view = "host"
	if not bool(session.call("is_online")):
		session.call("host", 0, str(MatchSettings.hero))
	_refresh()
	visible = true
	_start_button.grab_focus.call_deferred()


## Ouvre l'écran « Rejoindre » (adresse de l'hôte).
func open_join() -> void:
	view = "join"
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
	if code == "match_over":
		var result := str(args[0]) if not args.is_empty() else ""
		return str(translate.call("net.notice.match_over")).format({"result": translate.call("net.result." + result)})
	return str(translate.call("net.notice." + code))


## Texte d'un refus de la poignée de main (motif `code`, valeurs de l'invité et de l'hôte).
static func refusal_text(code: String, guest: String, host: String, translate: Callable) -> String:
	return str(translate.call(Handshake.reason_key(code))).format({"guest": guest, "host": host})


## Ferme le panneau ; quitte la session si elle n'a pas encore lancé de partie.
func cancel() -> void:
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


func _on_connect() -> void:
	_bind(NetSession.ensure(get_tree()))
	if bool(session.call("is_online")):
		return
	if int(session.call("join", _address.text)) == OK:
		_status.text = tr("net.status.connecting").format({"address": _address.text.strip_edges()})
	_refresh()


func _on_start() -> void:
	if session != null and bool(session.call("is_host")):
		session.call("start_match", _mode, str(MatchSettings.difficulty))


func _toggle_mode() -> void:
	_mode = "complete" if _mode == "tranche" else "tranche"
	_refresh()


func _on_state(_s: int) -> void:
	_refresh()


func _on_accepted(slot: int) -> void:
	_status.text = tr("net.status.accepted").format({"slot": slot})
	_refresh()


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
	var online := session != null and is_instance_valid(session) and bool(session.call("is_online"))
	var st := int(session.get("state")) if online else NetSession.State.OFFLINE
	var players: Array = session.call("lobby_players") if online else []
	_title.text = tr("net.host_title") if view == "host" else (tr("net.join_title") if view == "join" else tr("net.notice_title"))
	var lines: Array[String] = []
	for p: Dictionary in players:
		lines.append(tr("net.player_line").format({"slot": int(p["slot"]),
			"hero": Roster.data(str(p["hero_id"])).get("name", str(p["hero_id"]))}))
	_players.text = "\n".join(lines)
	_players.visible = not lines.is_empty()
	_address.visible = view == "join"
	_address.editable = not online
	_connect_button.visible = view == "join" and not online
	_mode_button.visible = view == "host"
	_mode_button.text = tr("net.mode").format({"mode": LaunchModel.MODES.get(_mode, _mode)})
	_start_button.visible = view == "host"
	_start_button.text = tr("net.start").format({"count": players.size()})
	_start_button.disabled = not (online and st == NetSession.State.HOSTING)
	_cancel_button.text = tr("net.back") if view == "notice" else tr("net.cancel")
	if view == "host":
		if not online:
			_status.text = tr("net.status.host_failed")
		elif st == NetSession.State.HOSTING:
			_status.text = tr("net.host_info").format({"port": int((session.get("config") as Dictionary).get("port", 0))})
		elif st == NetSession.State.LOADING:
			_status.text = tr("net.status.loading")
	elif view == "join" and online and st == NetSession.State.LOADING:
		_status.text = tr("net.status.loading")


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
