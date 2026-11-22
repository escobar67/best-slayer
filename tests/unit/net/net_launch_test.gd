extends GdUnitTestSuite
## Plan multijoueur E10a : lecture des arguments de lancement (`-- --net=host[:port]`, `--net=join:IP[:port]`, `--bot`),
## adresse saisie de l'hôte (DirectLobby), réglages de départ envoyés et validés (NetSession, fonctions pures).

const NetLaunch := preload("res://src/net/net_launch.gd")
const DirectLobby := preload("res://src/net/direct_lobby.gd")
const NetSession := preload("res://src/net/net_session.gd")


func test_host_and_join_arguments_are_read() -> void:
	var host := NetLaunch.parse_args(PackedStringArray(["--net=host:24690", "--expect=3", "--bot", "--quit-after=10"]))
	assert_str(str(host["net"])).is_equal("host")
	assert_int(int(host["port"])).is_equal(24690)
	assert_int(int(host["expect"])).is_equal(3)
	assert_bool(bool(host["bot"])).is_true()
	assert_float(float(host["quit_after"])).is_equal(10.0)
	var join := NetLaunch.parse_args(PackedStringArray(["--net=join:127.0.0.1:24690", "--hero=severe"]))
	assert_str(str(join["net"])).is_equal("join")
	assert_str(str(join["address"])).is_equal("127.0.0.1:24690")
	assert_str(str(join["hero"])).is_equal("severe")
	assert_str(str(NetLaunch.parse_args(PackedStringArray(["--net=host"]))["net"])).is_equal("host")
	assert_str(str(NetLaunch.parse_args(PackedStringArray([]))["net"])).is_equal("")


func test_typed_addresses_are_parsed() -> void:
	assert_dict(DirectLobby.parse_target("192.168.1.20:24681", 24680)) \
		.is_equal({"ok": true, "address": "192.168.1.20", "port": 24681})
	assert_dict(DirectLobby.parse_target(" 10.0.0.2 ", 24680)).is_equal({"ok": true, "address": "10.0.0.2", "port": 24680})
	assert_dict(DirectLobby.parse_target("[::1]:30000", 24680)).is_equal({"ok": true, "address": "::1", "port": 30000})
	assert_dict(DirectLobby.parse_target("fe80::1", 24680)).is_equal({"ok": true, "address": "fe80::1", "port": 24680})
	assert_str(str(DirectLobby.parse_target("", 24680)["reason"])).is_equal("empty")
	assert_str(str(DirectLobby.parse_target("pc:99999", 24680)["reason"])).is_equal("bad_port")
	assert_str(str(DirectLobby.parse_target("pc:abc", 24680)["reason"])).is_equal("bad_port")
	assert_str(str(DirectLobby.parse_target("pc:80", 24680)["reason"])).is_equal("bad_port")
	assert_str(str(DirectLobby.parse_target("mon pc", 24680)["reason"])).is_equal("bad_address")


func test_each_guest_gets_the_setup_with_its_own_slot_marked() -> void:
	# Arrange
	var base := {"seed": 99, "mode": "tranche", "difficulty": "normal",
		"players": [{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"}]}
	# Act
	var for_two := NetSession.setup_for(base, 2)
	# Assert
	assert_array((for_two["players"] as Array).map(func(p: Dictionary) -> bool: return bool(p["me"]))).is_equal([false, true])
	assert_dict(NetSession.parse_setup(for_two, 2)).is_equal(for_two)


func test_invalid_setups_are_refused() -> void:
	var good := NetSession.setup_for({"seed": 5, "mode": "tranche", "difficulty": "normal",
		"players": [{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"}]}, 2)
	# « moi » n'est pas mon emplacement
	assert_dict(NetSession.parse_setup(good, 3)).is_empty()
	# héros inconnu, emplacement hors plage, en double, graine d'un autre type
	for bad in [{"players": [{"slot": 2, "hero_id": "dragon", "me": true}]},
			{"players": [{"slot": 7, "hero_id": "breche", "me": true}]},
			{"players": [{"slot": 2, "hero_id": "breche", "me": true}, {"slot": 2, "hero_id": "severe"}]},
			{"seed": "5"}]:
		var d := good.duplicate(true)
		d.merge(bad, true)
		assert_dict(NetSession.parse_setup(d, 2)).override_failure_message("devait être refusé : %s" % bad).is_empty()


func test_network_players_are_never_local_bots() -> void:
	var players := NetSession.match_players([{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"}], 2)
	assert_array(players).is_equal([{"slot": 1, "hero_id": "fantassin", "is_local": false, "bot": false},
		{"slot": 2, "hero_id": "breche", "is_local": true, "bot": false}])


## Relecture M6 : « Rejouer » après une coop EN RÉSEAU ramène à l'accueil (la session est fermée) ; ailleurs, même arène.
func test_replay_after_an_online_match_goes_home() -> void:
	# Arrange
	var Hud: GDScript = load("res://src/ui/hud.gd")
	var online := Node.new()
	online.set_meta(&"online_match", true)
	var local := Node.new()
	# Act / Assert
	assert_str(str(Hud.call("replay_target", online))).is_equal("res://src/ui/main_menu.tscn")
	assert_str(str(Hud.call("replay_target", local))).is_empty()
	assert_str(str(Hud.call("replay_target", null))).is_empty()
	online.free()
	local.free()
