extends GdUnitTestSuite
## Plan multijoueur E23 (salon) : chaque joueur choisit son héros (un même héros peut être pris deux fois en PVE, GDD
## Multijoueur PVE règle 1), l'invité se dit prêt, l'hôte choisit le mode et la difficulté ; tout est diffusé à chaque
## invité. Deux « machines » dans ce processus, reliées par le transport en mémoire (aucune socket).

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")

var fx: RefCounted
var net: RefCounted


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()


func after_test() -> void:
	fx.call("cleanup")
	NetSession.take_notice()


## Hôte (Fantassin) et un invité (`hero`) au salon des deux côtés.
func _pair(hero := "breche") -> Array[Node]:
	var host: Node = fx.call("machine", "Host", net, Fixture.config())
	assert_int(int(host.call("host", 0, "fantassin"))).is_equal(OK)
	var guest: Node = fx.call("machine", "Guest", net, Fixture.config())
	guest.set("hello_override", {"hero_id": hero})
	assert_int(int(guest.call("join", "127.0.0.1"))).is_equal(OK)
	var both: bool = await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (guest.call("lobby_players") as Array).size() == 2)
	assert_bool(both).is_true()
	return [host, guest]


func test_guest_hero_choice_and_ready_reach_the_host_and_come_back() -> void:
	# Arrange
	var pair := await _pair()
	var host := pair[0]
	var guest := pair[1]
	assert_bool(bool(host.call("all_guests_ready"))).is_false()   # un invité qui vient d'entrer n'est pas prêt
	# Act
	assert_bool(bool(guest.call("choose_hero", "severe"))).is_true()
	assert_bool(bool(guest.call("set_ready", true))).is_true()
	var seen: bool = await fx.call("wait_until", func() -> bool: return bool(guest.call("is_ready", 2)))
	# Assert
	assert_bool(seen).is_true()
	assert_array(host.call("lobby_players")).is_equal([{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "severe"}])
	assert_array(guest.call("lobby_players")).is_equal(host.call("lobby_players"))
	assert_bool(bool(host.call("is_ready", 2))).is_true()
	assert_bool(bool(host.call("all_guests_ready"))).is_true()


func test_guest_who_changes_its_mind_is_no_longer_ready() -> void:
	# Arrange
	var pair := await _pair()
	var host := pair[0]
	var guest := pair[1]
	guest.call("set_ready", true)
	await fx.call("wait_until", func() -> bool: return bool(host.call("is_ready", 2)))
	# Act
	guest.call("set_ready", false)
	var back: bool = await fx.call("wait_until", func() -> bool: return not bool(guest.call("is_ready", 2)))
	# Assert
	assert_bool(back).is_true()
	assert_bool(bool(host.call("all_guests_ready"))).is_false()


func test_the_same_hero_can_be_taken_twice() -> void:
	# Arrange
	var pair := await _pair()
	var host := pair[0]
	var guest := pair[1]
	# Act
	guest.call("choose_hero", "fantassin")
	var same: bool = await fx.call("wait_until", func() -> bool:
		return (host.call("lobby_players") as Array)[1]["hero_id"] == "fantassin")
	# Assert
	assert_bool(same).is_true()
	assert_array(host.call("lobby_players")).is_equal([{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "fantassin"}])


func test_host_mode_and_difficulty_are_shown_to_the_guest() -> void:
	# Arrange
	var pair := await _pair()
	var host := pair[0]
	var guest := pair[1]
	# Act
	assert_bool(bool(host.call("set_lobby_options", "complete", "cauchemar"))).is_true()
	var seen: bool = await fx.call("wait_until", func() -> bool:
		return (guest.get("lobby_options") as Dictionary).get("difficulty") == "cauchemar")
	# Assert
	assert_bool(seen).is_true()
	assert_dict(guest.get("lobby_options")).is_equal({"mode": "complete", "difficulty": "cauchemar", "map": "cour"})


func test_host_map_is_shown_to_the_guest() -> void:
	# Arrange
	var pair := await _pair()
	var host := pair[0]
	var guest := pair[1]
	# Act
	assert_bool(bool(host.call("set_lobby_options", "tranche", "normal", "radome"))).is_true()
	var seen: bool = await fx.call("wait_until", func() -> bool:
		return (guest.get("lobby_options") as Dictionary).get("map") == "radome")
	# Assert : la carte arrive, mode et difficulté restent
	assert_bool(seen).is_true()
	assert_dict(guest.get("lobby_options")).is_equal({"mode": "tranche", "difficulty": "normal", "map": "radome"})


func test_unknown_hero_or_option_and_guest_options_are_refused() -> void:
	# Arrange
	var pair := await _pair()
	var host := pair[0]
	var guest := pair[1]
	# Act / Assert
	assert_bool(bool(host.call("choose_hero", "dragon"))).is_false()
	assert_bool(bool(host.call("set_lobby_options", "marathon", "normal"))).is_false()
	assert_bool(bool(host.call("set_lobby_options", "tranche", "facile"))).is_false()
	assert_bool(bool(guest.call("set_lobby_options", "complete", "normal"))).is_false()   # seul l'hôte choisit
	assert_bool(bool(host.call("set_lobby_options", "tranche", "normal", "volcan"))).is_false()   # carte inconnue
	assert_dict(host.get("lobby_options")).is_equal({"mode": "tranche", "difficulty": "normal", "map": "cour"})
	# Un « choix » de salon forgé avec un héros inconnu est ignoré par l'hôte
	Callable(guest, "_rpc_lobby_choice").rpc_id(1, "dragon", true)
	await fx.call("frames", 6)
	assert_array(host.call("lobby_players")).is_equal([{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"}])
	assert_bool(bool(host.call("is_ready", 2))).is_false()


func test_guest_cannot_change_hero_once_the_match_is_prepared() -> void:
	# Arrange
	var pair := await _pair()
	var host := pair[0]
	var guest := pair[1]
	guest.call("set_ready", true)
	await fx.call("wait_until", func() -> bool: return bool(host.call("is_ready", 2)))
	assert_int(int(host.call("start_match", "tranche", "normal", 1234))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	# Act
	var asked := bool(guest.call("choose_hero", "demain_9"))
	await fx.call("frames", 6)
	# Assert
	assert_bool(asked).is_false()
	assert_str(str((host.get("setup")["players"] as Array)[1]["hero_id"])).is_equal("breche")
