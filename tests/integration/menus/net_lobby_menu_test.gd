extends GdUnitTestSuite
## Plan multijoueur E10a, E23 : boutons « Héberger une coop » / « Rejoindre… » de l'accueil (ligne secondaire : l'ordre
## validé de l'accueil ne change pas), salon de l'hôte (adresses à donner, joueurs à leur couleur, héros, mode,
## difficulté, lancement quand tous sont prêts), salon de l'invité, écran « Rejoindre » et message laissé par une
## session fermée de force. Le salon passe par une session à transport en mémoire (aucune socket ouverte).

const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const NetLobbyPanel := preload("res://src/ui/net_lobby_panel.gd")
const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const PlayerColors := preload("res://src/core/player_colors.gd")
const SETTINGS_KEYS := ["mode", "seed", "hero", "difficulty", "map", "mutators", "resume", "team_mode"]

var session: Node
var _saved := {}


func before_test() -> void:
	NetSession.take_notice()
	var ms := get_tree().root.get_node("MatchSettings")
	for key: String in SETTINGS_KEYS:
		_saved[key] = ms.get(key)


func after_test() -> void:
	if is_instance_valid(session):
		session.set("role", "host" if session.get("role") == "host" else "")
		session.call("leave", true)
		session.free()
	NetSession.take_notice()
	var ms := get_tree().root.get_node("MatchSettings")
	ms.call("reset_players")
	for key: String in _saved:
		ms.set(key, _saved[key])


## Session de la racine sur un transport en mémoire (les scènes demandées sont notées dans `loaded`, pas chargées).
func _root_session(loaded: Array = []) -> Dictionary:
	session = NetSession.new()
	session.name = NetSession.NODE_NAME
	session.set("transport", FakeTransport.new())
	var cfg: Dictionary = (GameData.get_domain("net") as Dictionary).duplicate()
	session.set("config", cfg)
	session.set("scene_loader", func(p: String) -> void: loaded.append(p))
	get_tree().root.add_child(session)
	return cfg


## Salon de l'hôte ouvert depuis l'accueil (adresses de ce PC posées par le test).
func _host_panel(addresses: Array = ["192.168.1.20"]) -> Control:
	MatchSettings.hero = "fantassin"
	MatchSettings.difficulty = "normal"
	MatchSettings.map = "cour"
	var menu := await _menu()
	var panel := menu.find_child("NetLobbyPanel", true, false) as Control
	panel.set("local_addresses", addresses)
	(menu.find_child("NetHostButton", true, false) as Button).pressed.emit()
	await await_idle_frame()
	return panel


func _menu() -> Control:
	var menu: Control = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	return menu


func test_home_has_the_two_network_buttons_on_a_secondary_row() -> void:
	var menu := await _menu()
	var row := menu.find_child("NetRow", true, false) as HBoxContainer
	assert_object(row).is_not_null()
	var host := row.get_node("NetHostButton") as Button
	var join := row.get_node("NetJoinButton") as Button
	assert_str(host.text).is_equal(tr("menu.net_host"))
	assert_str(join.text).is_equal(tr("menu.net_join"))
	assert_int(host.focus_mode).is_equal(Control.FOCUS_ALL)   # clavier et manette


func test_join_screen_asks_for_the_host_address() -> void:
	# Arrange
	var menu := await _menu()
	# Act
	(menu.find_child("NetJoinButton", true, false) as Button).pressed.emit()
	await await_idle_frame()
	# Assert
	var panel := menu.find_child("NetLobbyPanel", true, false) as Control
	assert_bool(panel.visible).is_true()
	assert_bool((menu.get("_main_box") as Control).visible).is_false()
	assert_bool((panel.get_node("Address") as LineEdit).visible).is_true()
	assert_bool((panel.get_node("ConnectButton") as Button).visible).is_true()
	assert_bool((panel.get_node("StartButton") as Button).visible).is_false()
	# Échap / B ferme et rend l'accueil
	panel.call("cancel")
	assert_bool(panel.visible).is_false()
	assert_bool((menu.get("_main_box") as Control).visible).is_true()


func test_host_lobby_shows_the_port_the_players_and_start() -> void:
	# Arrange : la session de la racine, sur un transport en mémoire
	session = NetSession.new()
	session.name = NetSession.NODE_NAME
	session.set("transport", FakeTransport.new())
	var cfg: Dictionary = (GameData.get_domain("net") as Dictionary).duplicate()
	session.set("config", cfg)
	get_tree().root.add_child(session)
	var menu := await _menu()
	# Act
	(menu.find_child("NetHostButton", true, false) as Button).pressed.emit()
	await await_idle_frame()
	# Assert
	var panel := menu.find_child("NetLobbyPanel", true, false) as Control
	var start := panel.get_node("StartButton") as Button
	assert_bool(bool(session.call("is_host"))).is_true()
	assert_str((panel.get_node("Status") as Label).text).contains(str(int(cfg["port"])))
	assert_str((panel.get_node("Players") as Label).text).contains("1")
	assert_bool(start.visible and not start.disabled).is_true()
	assert_str(start.text).is_equal(tr("net.start").format({"count": 1}))
	# Quitter le salon ferme la session
	panel.call("cancel")
	assert_bool(bool(session.call("is_online"))).is_false()


func test_forced_return_message_is_shown_on_arrival() -> void:
	# Arrange : une session fermée de force a laissé un message (refus de version)
	NetSession.notice = {"code": "refused", "args": ["data_version", "27", "29"]}
	# Act
	var menu := await _menu()
	# Assert
	var panel := menu.find_child("NetLobbyPanel", true, false) as Control
	assert_bool(panel.visible).is_true()
	var text := (panel.get_node("Status") as Label).text
	assert_str(text).is_equal(tr("net.refuse.data_version").format({"guest": "27", "host": "29"}))
	assert_str(text).contains("27")
	assert_str(text).contains("29")
	assert_dict(NetSession.take_notice()).is_empty()


func test_every_refusal_and_notice_has_a_french_text() -> void:
	for code in ["protocol", "data_version", "content_hash", "gen_version", "game_version", "malformed", "full",
			"in_progress", "bad_rejoin", "rejoin_busy"]:
		var text := NetLobbyPanel.refusal_text(code, "1", "2", tr)
		assert_bool(text.begins_with("net.")).override_failure_message("net.refuse.%s sans traduction" % code).is_false()
	for code in ["host_left", "ready_timeout", "start_timeout", "bad_setup", "connect_failed", "connect_timeout",
			"auth_failed", "rejoin_wait"]:
		assert_bool(NetLobbyPanel.notice_text({"code": code}, tr).begins_with("net.")).override_failure_message(code).is_false()
	assert_bool(tr("net.fail.rejoin_wait").begins_with("net.")).is_false()   # échec de connexion d'un retour
	assert_str(NetLobbyPanel.notice_text({"code": "match_over", "args": ["won"]}, tr)).contains(tr("net.result.won"))
	# Hôte parti en pleine partie (E27) : bilan du joueur et gains de méta gardés
	var left := NetLobbyPanel.notice_text({"code": "host_left", "args": [4, 33, 7]}, tr)
	assert_str(left).is_equal(tr("net.notice.host_left_summary").format({"wave": 4, "kills": 33, "pm": 7}))
	assert_str(left).contains("33")


func test_host_waits_for_every_guest_to_be_ready_before_start() -> void:
	# Arrange : un invité au salon, pas encore prêt
	_root_session()
	var panel := await _host_panel()
	var start := panel.get_node("StartButton") as Button
	var lobby: Dictionary = session.get("lobby")
	lobby[2] = {"hero_id": "breche"}
	# Act
	session.emit_signal("lobby_changed")
	# Assert
	var row := panel.find_child("Player2", true, false) as Label
	assert_str(row.text).contains(tr("net.lobby.state.waiting"))
	assert_str(row.text).contains("Brèche")
	assert_object(row.get_theme_color("font_color")).is_equal(PlayerColors.of(2, GameData.get_domain("arena_waves")))
	assert_bool(start.disabled).is_true()
	assert_str(start.text).is_equal(tr("net.lobby.wait_ready").format({"ready": 1, "count": 2}))
	assert_str((panel.get_node("Players") as Label).text).is_equal(tr("net.lobby.players").format({"count": 2, "max": 4}))
	# Prêt : on peut lancer
	(session.get("lobby_ready") as Dictionary)[2] = true
	session.emit_signal("lobby_changed")
	assert_str((panel.find_child("Player2", true, false) as Label).text).contains(tr("net.lobby.state.ready"))
	assert_bool(start.disabled).is_false()
	assert_str(start.text).is_equal(tr("net.start").format({"count": 2}))


func test_host_hero_mode_and_difficulty_buttons_cycle_with_press_and_left() -> void:
	# Arrange
	_root_session()
	var panel := await _host_panel()
	var hero := panel.get_node("HeroButton") as Button
	# Act : appui → héros suivant ; mode et difficulté suivants
	hero.pressed.emit()
	(panel.get_node("ModeButton") as Button).pressed.emit()
	(panel.get_node("DifficultyButton") as Button).pressed.emit()
	# Assert
	assert_array(session.call("lobby_players")).is_equal([{"slot": 1, "hero_id": "breche"}])
	assert_str(hero.text).contains("Brèche")
	assert_dict(session.get("lobby_options")).is_equal({"mode": "complete", "difficulty": "difficile", "map": "cour"})
	assert_str((panel.get_node("DifficultyButton") as Button).text).is_equal(
		tr("net.lobby.difficulty").format({"difficulty": "Difficile"}))
	# Gauche → précédent (manette, clavier)
	var left := InputEventAction.new()
	left.action = "ui_left"
	left.pressed = true
	hero.gui_input.emit(left)
	assert_array(session.call("lobby_players")).is_equal([{"slot": 1, "hero_id": "fantassin"}])


func test_start_uses_the_lobby_mode_and_difficulty() -> void:
	# Arrange
	var loaded: Array = []
	_root_session(loaded)
	var panel := await _host_panel()
	session.call("set_lobby_options", "complete", "cauchemar")
	# Act
	(panel.get_node("StartButton") as Button).pressed.emit()
	# Assert
	var setup: Dictionary = session.get("setup")
	assert_str(str(setup.get("mode"))).is_equal("complete")
	assert_str(str(setup.get("difficulty"))).is_equal("cauchemar")
	assert_array(loaded).contains([NetSession.ARENA])


func test_host_map_button_cycles_and_start_loads_that_map() -> void:
	# Arrange : salon ouvert depuis le menu, carte du menu = Cour
	var loaded: Array = []
	_root_session(loaded)
	var panel := await _host_panel()
	var map_button := panel.get_node("MapButton") as Button
	assert_bool(map_button.visible).is_true()
	var maps := GameData.get_domain("arena_maps")
	var order := NetSession.online_maps(maps)
	# Act : appui → carte suivante jouable en ligne
	map_button.pressed.emit()
	var next := order[1]
	# Assert : la carte change et son nom est affiché ; « Lancer » charge sa scène
	assert_str(str((session.get("lobby_options") as Dictionary)["map"])).is_equal(next)
	assert_str(map_button.text).is_equal(tr("net.lobby.map").format({"map": NetLobbyPanel.map_label(maps, next, tr)}))
	(panel.get_node("StartButton") as Button).pressed.emit()
	assert_str(str((session.get("setup") as Dictionary)["map"])).is_equal(next)
	assert_array(loaded).contains([MapCatalog.scene(maps, next)])


func test_start_announces_the_map_the_host_really_loads() -> void:
	# Arrange : carte inconnue posée sans passer par `set_lobby_options`
	var loaded: Array = []
	_root_session(loaded)
	var panel := await _host_panel()
	session.set("lobby_options", {"mode": "tranche", "difficulty": "normal", "map": "volcan"})
	# Act
	(panel.get_node("StartButton") as Button).pressed.emit()
	# Assert : l'hôte annonce la carte par défaut, celle qu'il charge
	assert_str(str((session.get("setup") as Dictionary)["map"])).is_equal("cour")
	assert_array(loaded).contains([NetSession.ARENA])


func test_host_lobby_starts_on_the_map_chosen_in_the_menu() -> void:
	# Arrange : le Radôme choisi sur l'écran de lancement
	_root_session()
	MatchSettings.map = "radome"
	var menu := await _menu()
	var panel := menu.find_child("NetLobbyPanel", true, false) as Control
	panel.set("local_addresses", ["192.168.1.20"])
	# Act
	(menu.find_child("NetHostButton", true, false) as Button).pressed.emit()
	await await_idle_frame()
	# Assert
	assert_str(str((session.get("lobby_options") as Dictionary)["map"])).is_equal("radome")
	MatchSettings.map = "cour"


func test_share_line_lists_the_local_and_private_network_addresses() -> void:
	# Arrange
	var cfg := _root_session()
	var port := int(cfg["port"])
	# Act
	var panel := await _host_panel(["127.0.0.1", "192.168.1.20", "100.101.2.3", "169.254.3.4", "fe80::1"])
	# Assert
	var text := (panel.get_node("Share") as Label).text
	assert_bool((panel.get_node("Share") as Label).visible).is_true()
	assert_str(text).contains("192.168.1.20:%d" % port)
	assert_str(text).contains(tr("net.lobby.tunnel").format({"address": "100.101.2.3:%d" % port}))
	assert_str(text).not_contains("127.0.0.1")
	assert_str(text).not_contains("169.254")
	assert_str(NetLobbyPanel.share_text([], port, "", tr)).is_equal(tr("net.lobby.share_none"))
	# Ouverture automatique du port (E28) : adresse partagée par l'opérateur → message Tailscale / ZeroTier
	session.set("nat_status", "cgnat")
	session.emit_signal("lobby_changed")
	assert_str((panel.get_node("Share") as Label).text).contains(tr("net.nat.cgnat"))
	assert_str(tr("net.nat.cgnat")).contains("Tailscale")
	session.set("nat_status", "open")
	session.set("public_address", "82.64.1.2")
	session.emit_signal("lobby_changed")
	assert_str((panel.get_node("Share") as Label).text).contains("82.64.1.2:%d" % port)
	assert_str(NetLobbyPanel.share_text([], port, "82.64.1.2", tr)).contains("82.64.1.2:%d" % port)


func test_guest_lobby_shows_hero_ready_and_the_host_options() -> void:
	# Arrange : un invité accepté (emplacement 2), salon reçu de l'hôte
	_root_session()
	var menu := await _menu()
	var panel := menu.find_child("NetLobbyPanel", true, false) as Control
	panel.call("open_join")
	panel.call("_bind", session)
	session.set("role", "guest")
	session.set("my_slot", 2)
	session.set("lobby", {1: {"hero_id": "fantassin"}, 2: {"hero_id": "severe"}})
	session.set("lobby_options", {"mode": "complete", "difficulty": "difficile", "map": "radome"})
	session.set("state", NetSession.State.LOBBY)
	# Act
	session.emit_signal("lobby_changed")
	# Assert
	assert_bool((panel.get_node("HeroButton") as Button).visible).is_true()
	assert_str((panel.get_node("HeroButton") as Button).text).contains("Sévère")
	var ready := panel.get_node("ReadyButton") as Button
	assert_bool(ready.visible).is_true()
	assert_str(ready.text).is_equal(tr("net.lobby.ready"))
	assert_str((panel.get_node("Options") as Label).text).contains("Difficile")
	assert_str((panel.get_node("Options") as Label).text).contains(tr("map.radome"))
	assert_bool((panel.get_node("MapButton") as Button).visible).is_false()
	assert_bool((panel.get_node("StartButton") as Button).visible).is_false()
	assert_bool((panel.get_node("ModeButton") as Button).visible).is_false()
	assert_bool((panel.get_node("ConnectButton") as Button).visible).is_false()
	assert_bool((panel.get_node("Address") as LineEdit).visible).is_false()   # au salon : plus de saisie d'adresse
	assert_str((panel.find_child("Player2", true, false) as Label).text).contains(tr("net.lobby.you"))
	session.set("state", NetSession.State.OFFLINE)
	session.set("role", "")


## « Rejouer ensemble » (retour du premier test entre amis, 2026-11-22) : de retour à l'accueil avec une session restée
## ouverte, l'hôte retrouve son salon (mêmes joueurs, message de retour) sans repasser par « Héberger une coop ».
func test_home_reopens_the_host_lobby_kept_after_a_match() -> void:
	# Arrange : salon de l'hôte ouvert (session restée ouverte après la partie), un invité au salon
	_root_session()
	assert_int(int(session.call("host", 0, "fantassin"))).is_equal(OK)
	(session.get("lobby_ready") as Dictionary)[2] = true
	session.call("_back_to_lobby")   # fin de partie : salon gardé, plus personne de prêt
	assert_dict(session.get("lobby_ready")).is_empty()
	(session.get("lobby") as Dictionary)[2] = {"hero_id": "breche"}
	# Act : l'écran de fin a mené à l'accueil
	var menu := await _menu()
	# Assert
	var panel := menu.find_child("NetLobbyPanel", true, false) as Control
	assert_bool(panel.visible).is_true()
	assert_str(str(panel.get("view"))).is_equal("host")
	assert_str((panel.get_node("Status") as Label).text).contains(tr("net.status.back_in_lobby"))
	assert_str((panel.find_child("Player2", true, false) as Label).text).contains("Brèche")
	assert_bool((panel.get_node("StartButton") as Button).disabled).is_true()   # l'invité doit se remettre prêt
	assert_bool(bool(session.call("is_online"))).is_true()


## Même retour côté invité : son salon s'ouvre, bouton « Prêt » en main.
func test_home_reopens_the_guest_lobby_kept_after_a_match() -> void:
	# Arrange : invité accepté, au salon
	_root_session()
	session.set("role", "guest")
	session.set("my_slot", 2)
	session.set("lobby", {1: {"hero_id": "fantassin"}, 2: {"hero_id": "severe"}})
	session.set("state", NetSession.State.LOBBY)
	# Act
	var menu := await _menu()
	await await_idle_frame()
	# Assert
	var panel := menu.find_child("NetLobbyPanel", true, false) as Control
	assert_bool(panel.visible).is_true()
	assert_str(str(panel.get("view"))).is_equal("join")
	assert_str((panel.get_node("Status") as Label).text).is_equal(tr("net.status.back_in_lobby"))
	var ready := panel.get_node("ReadyButton") as Button
	assert_bool(ready.visible).is_true()
	assert_bool(ready.has_focus()).is_true()
	session.set("state", NetSession.State.OFFLINE)
	session.set("role", "")
