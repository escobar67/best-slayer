extends GdUnitTestSuite
## Plan multijoueur E10a / E11 avec le VRAI transport ENet (UDP sur 127.0.0.1), deux SceneMultiplayer dans ce processus :
## l'invité est accepté ; un invité d'une autre data_version est refusé avec son motif ; le serveur est créé pour
## max_players − 1 invités. Port dédié aux tests (hors du port du jeu).

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const EnetTransport := preload("res://src/net/enet_transport.gd")
const GameData := preload("res://src/core/game_data.gd")

## Port réservé à ce test (le jeu écoute sur net.json > port).
const TEST_PORT := 24771
## Images au plus pour une connexion sur la boucle locale (≈ 4 s).
const MAX_FRAMES := 240

var fx: RefCounted


func before_test() -> void:
	fx = Fixture.new(self)
	NetSession.take_notice()


func after_test() -> void:
	fx.call("cleanup")
	await get_tree().process_frame
	NetSession.take_notice()


func _cfg() -> Dictionary:
	return Fixture.config({"port": TEST_PORT})


func test_enet_guest_is_accepted_and_server_holds_three_guests_plus_spare_connections() -> void:
	# Arrange
	var host_transport := EnetTransport.new()
	var host: Node = fx.call("machine", "Host", host_transport, _cfg())
	var guest: Node = fx.call("machine", "Guest", EnetTransport.new(), _cfg())
	guest.set("hello_override", {"hero_id": "severe"})
	# Act
	assert_int(int(host.call("host", 0, "fantassin"))).is_equal(OK)
	assert_int(int(guest.call("join", "127.0.0.1:%d" % TEST_PORT))).is_equal(OK)
	var ok: bool = await fx.call("wait_until", func() -> bool:
		return (host.call("lobby_players") as Array).size() == 2 and int(guest.get("state")) == NetSession.State.LOBBY,
		MAX_FRAMES)
	# Assert
	assert_bool(ok).is_true()
	# 3 invités + des connexions de réserve (des pairs muets en cours d'authentification ne bloquent pas le salon)
	assert_int(host_transport.max_clients).is_equal(int(_cfg()["max_players"]) - 1 + int(_cfg()["spare_connections"]))
	assert_int(int(guest.get("my_slot"))).is_equal(2)
	assert_array(host.call("lobby_players")).is_equal([{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "severe"}])


func test_enet_guest_with_other_data_version_is_refused_with_reason() -> void:
	# Arrange
	var host: Node = fx.call("machine", "Host", EnetTransport.new(), _cfg())
	var guest: Node = fx.call("machine", "Guest", EnetTransport.new(), _cfg())
	guest.set("hello_override", {"data_version": 1})
	var refusals: Array = []
	guest.connect("refused", func(code: String, g: String, h: String) -> void: refusals.append([code, g, h]))
	# Act
	host.call("host", 0, "fantassin")
	guest.call("join", "127.0.0.1:%d" % TEST_PORT)
	await fx.call("wait_until", func() -> bool: return not refusals.is_empty(), MAX_FRAMES)
	# Assert
	assert_array(refusals).is_equal([["data_version", "1", str(GameData.data_version)]])
	assert_int(int(host.get("registry").call("count"))).is_equal(1)
	assert_array(Fixture.mp_of(host).get_peers()).is_empty()
