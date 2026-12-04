extends GdUnitTestSuite
## Audit point 11 (Haute) : un invité modifié qui envoie deux trames par tick ne fait pas jouer à son héros prédit plus de
## pas que le budget de l'hôte (au plus N + input_step_budget_margin pas sur N ticks de l'hôte, net.json). Deux
## « machines » dans ce processus, reliées par le transport en mémoire (`net_fixture.gd`).

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const InputChannel := preload("res://src/net/input_channel.gd")

## Ticks de l'hôte pendant lesquels l'invité triche.
const CHEAT_TICKS := 240

var fx: RefCounted
var net: RefCounted


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()


func after_test() -> void:
	fx.call("cleanup")
	NetSession.take_notice()


func test_guest_sending_two_frames_per_tick_plays_no_more_than_the_step_budget() -> void:
	# Arrange : hôte, invité « breche » (héros prédit, net.json > prediction_heroes) dans l'emplacement 2, partie lancée
	var cfg := Fixture.config()
	var host: Node = fx.call("machine", "Host", net, cfg)
	assert_int(int(host.call("host", 0, "fantassin"))).is_equal(OK)
	var guest: Node = fx.call("machine", "Guest", net, Fixture.config())
	guest.set("hello_override", {"hero_id": "breche"})
	assert_int(int(guest.call("join", "127.0.0.1"))).is_equal(OK)
	await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (host.call("lobby_players") as Array).size() == 2)
	var server := Fixture.FakeServer.new()
	add_child(server)
	var hero := Fixture.FakeHero.new()
	hero.slot = 2
	hero.hero_id = "breche"
	add_child(hero)
	server.set("hero_list", [hero])
	assert_int(int(host.call("start_match", "tranche", "normal", 1234))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", null, [], null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	host.call("attach_match", server)
	assert_bool(await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.RUNNING)).is_true()
	var start := int(server.get("tick"))
	# Act : client modifié, deux trames NOUVELLES par tick de l'hôte (son héros avancerait deux fois plus vite)
	var t := 0
	for i in CHEAT_TICKS:
		var frames: Array = []
		for k in 2:
			t += 1
			frames.append(Fixture.frame(t, Vector2.RIGHT))
		guest.call("rpc_id", 1, "_rpc_input", InputChannel.encode(frames))
		await get_tree().physics_frame
	var elapsed := int(server.get("tick")) - start
	# Assert : au plus N + marge pas joués sur N ticks, et le héros n'est pas gelé pour autant
	var played := ((server.get("inputs") as Dictionary).get(2, []) as Array).size()
	var margin := int(cfg.get("input_step_budget_margin", 20))
	assert_int(margin).is_greater(0)
	assert_int(played).is_less_equal(elapsed + margin)
	assert_int(played).is_greater_equal(elapsed - 20)
	server.queue_free()
	hero.queue_free()
