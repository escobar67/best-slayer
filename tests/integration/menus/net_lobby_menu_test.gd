extends GdUnitTestSuite
## Plan multijoueur E10a : boutons provisoires « Héberger une coop » / « Rejoindre… » de l'accueil (ligne secondaire :
## l'ordre validé de l'accueil ne change pas), salon de l'hôte, écran « Rejoindre » et message laissé par une session
## fermée de force. Le salon de l'hôte passe par une session à transport en mémoire (aucune socket ouverte).

const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const NetLobbyPanel := preload("res://src/ui/net_lobby_panel.gd")
const GameData := preload("res://src/core/game_data.gd")

var session: Node


func before_test() -> void:
	NetSession.take_notice()


func after_test() -> void:
	if is_instance_valid(session):
		session.call("leave", true)
		session.free()
	NetSession.take_notice()
	var ms := get_tree().root.get_node("MatchSettings")
	ms.call("reset_players")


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
			"in_progress", "bad_rejoin"]:
		var text := NetLobbyPanel.refusal_text(code, "1", "2", tr)
		assert_bool(text.begins_with("net.")).override_failure_message("net.refuse.%s sans traduction" % code).is_false()
	for code in ["host_left", "ready_timeout", "start_timeout", "bad_setup", "connect_failed", "connect_timeout",
			"auth_failed"]:
		assert_bool(NetLobbyPanel.notice_text({"code": code}, tr).begins_with("net.")).override_failure_message(code).is_false()
	assert_str(NetLobbyPanel.notice_text({"code": "match_over", "args": ["won"]}, tr)).contains(tr("net.result.won"))
