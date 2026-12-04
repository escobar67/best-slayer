extends GdUnitTestSuite
## Retour du test coop du 2026-12-03, à 3 joueurs (Sévère hôte, Fantassin, Demain-9) : chaque invité ne voyait que ses
## propres attaques ; les croissants de Sévère restaient figés en l'air chez les autres. L'hôte envoie maintenant les
## trames de chaque héros (E_FRAMES) ; l'invité les rejoue sur la réplique au tick d'affichage (marionnette : gestes et
## effets seulement, position et dégâts de l'hôte). Ici : la VRAIE arène de l'invité Fantassin (emplacement 2), avec les
## répliques de Sévère (1) et de Demain-9 (3), et le même chemin d'événements que le réseau (ReplicaWorld).

const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const ReplicaWorld := preload("res://src/net/replica_world.gd")
const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const HostReplicator := preload("res://src/net/host_replicator.gd")

const PERIOD := 3
const SEVERE := 1
const ME := 2
const DEMAIN := 3

var fixture: RefCounted
var arena: Node
var catcher: CoopFixture.ErrorCatcher
var world: RefCounted
var tick := 600


func before_test() -> void:
	fixture = CoopFixture.new()
	fixture.call("begin", [{"slot": SEVERE, "hero_id": "severe", "is_local": false, "bot": false},
		{"slot": ME, "hero_id": "fantassin", "is_local": true, "bot": false},
		{"slot": DEMAIN, "hero_id": "demain_9", "is_local": false, "bot": false}], "coop")
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	Rng.begin_match(CoopFixture.SEED)
	Rng.authority_override = 0
	tick = 600


func after_test() -> void:
	Rng.authority_override = -1
	OS.remove_logger(catcher)
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _load() -> void:
	arena = (load(CoopFixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	var in_arena := func() -> Array:
		return get_tree().get_nodes_in_group("player").filter(func(h: Node) -> bool: return arena.is_ancestor_of(h))
	for i in 60:
		var list: Array = in_arena.call()
		if list.size() == 3 and list.all(func(h: Node) -> bool: return bool(h.get("replica"))):
			break
		await get_tree().physics_frame
	await get_tree().physics_frame
	world = ReplicaWorld.new()
	world.call("attach", arena, arena.get_node("WaveManager"), arena.get_node("MatchServer"), in_arena.call(),
		GameData.get_domain("net"))
	world.set("predicted_slot", ME)


## Trames de l'hôte pour `slot` : `count` trames, la dernière au tick `last`, `buttons` sur la dernière seulement.
func _frames(slot: int, last: int, count: int, buttons := 0) -> Array:
	var list: Array = []
	for i in count:
		list.append(InputFrame.make(last - count + 1 + i, Vector2.ZERO, 0.0, buttons if i == count - 1 else 0))
	return [EventBatch.E_FRAMES, slot, last, InputChannel.encode(list)]


## Un envoi de l'hôte (événements puis instantané des 3 héros immobiles), puis `PERIOD` ticks de placement.
func _send(events: Array = []) -> void:
	tick += PERIOD
	var heroes: Array = []
	for slot: int in [SEVERE, ME, DEMAIN]:
		heroes.append({"slot": slot, "pos": Vector3(-3.0 + 3.0 * slot, 0.0, 3.0), "yaw": 0.0, "hp": 100.0,
			"hp_max": 100.0, "flags": 0})
	world.call("on_events", tick, PackedByteArray(), events)
	world.call("on_snapshot", SnapshotCodec.encode(tick, heroes, []), Time.get_ticks_msec())
	for i in PERIOD:
		await get_tree().physics_frame
		world.call("process", 1.0 / 60.0, Time.get_ticks_msec())


func _crescent_positions(h: Node) -> Array:
	var kit: RefCounted = h.get("_roster_kit")
	var out: Array = []
	for f: RefCounted in (kit.get("crescents") as RefCounted).get("_fragments"):
		out.append((f.get("mesh") as Node3D).global_position)
	return out


func test_guest_replays_the_attacks_of_the_two_other_players() -> void:
	# Arrange : 3 joueurs ; l'horloge de l'invité se cale (instantanés sans trames)
	await _load()
	var severe := world.call("hero", SEVERE) as Node
	var me := world.call("hero", ME) as Node
	var demain := world.call("hero", DEMAIN) as Node
	var attacks := {SEVERE: 0, ME: 0, DEMAIN: 0}
	for slot: int in attacks:
		(world.call("hero", slot) as Node).connect("attacked", func(_step: int) -> void: attacks[slot] += 1)
	for i in 10:
		await _send()
	# Act : l'hôte envoie les trames des 3 héros, un clic d'attaque pour chacun
	await _send([_frames(SEVERE, tick + PERIOD, PERIOD, InputFrame.ATTACK), _frames(ME, tick + PERIOD, PERIOD,
		InputFrame.ATTACK), _frames(DEMAIN, tick + PERIOD, PERIOD, InputFrame.ATTACK)])
	for i in 6:
		await _send([_frames(SEVERE, tick + PERIOD, PERIOD), _frames(DEMAIN, tick + PERIOD, PERIOD)])
	# Assert : Sévère et Demain-9 attaquent ici (leurs effets se jouent) ; le héros prédit de ce poste ne rejoue rien
	assert_bool(bool(severe.get("puppet"))).is_true()
	assert_bool(bool(demain.get("puppet"))).is_true()
	assert_bool(bool(me.get("puppet"))).is_false()
	assert_int(int(attacks[SEVERE])).is_equal(1)
	assert_int(int(attacks[DEMAIN])).is_equal(1)
	assert_int(int(attacks[ME])).is_equal(0)
	# Leurs positions restent celles de l'hôte (la marionnette ne se déplace pas elle-même)
	assert_float((severe as Node3D).global_position.distance_to(Vector3(0.0, 0.0, 3.0))).is_less(0.05)
	assert_array(catcher.errors).is_empty()


func test_gesture_events_are_not_replayed_twice_on_a_puppet() -> void:
	# Arrange : Demain-9 est déjà marionnette
	await _load()
	var demain := world.call("hero", DEMAIN) as Node
	var attacks := [0]
	demain.connect("attacked", func(_step: int) -> void: attacks[0] += 1)
	for i in 10:
		await _send([_frames(DEMAIN, tick + PERIOD, PERIOD)])
	# Act : l'événement de geste de l'hôte arrive avec la trame qui porte le même clic
	await _send([[EventBatch.E_HERO, DEMAIN, EventBatch.HERO_ATTACK, 0], _frames(DEMAIN, tick + PERIOD, PERIOD,
		InputFrame.ATTACK)])
	for i in 4:
		await _send([_frames(DEMAIN, tick + PERIOD, PERIOD)])
	# Assert : un seul coup joué (celui de la trame)
	assert_int(attacks[0]).is_equal(1)


func test_severe_crescents_orbit_on_another_players_screen() -> void:
	# Arrange : la Sévère de l'hôte, vue par cet invité, sans attaque
	await _load()
	var severe := world.call("hero", SEVERE) as Node
	for i in 10:
		await _send([_frames(SEVERE, tick + PERIOD, PERIOD)])
	var before := _crescent_positions(severe)
	# Act : une demi-seconde
	for i in 10:
		await _send([_frames(SEVERE, tick + PERIOD, PERIOD)])
	var after := _crescent_positions(severe)
	# Assert : les croissants tournent autour d'elle (avant : figés là où ils étaient)
	assert_int(before.size()).is_greater(0)
	var moved := 0
	for i in before.size():
		if (before[i] as Vector3).distance_to(after[i]) > 0.05:
			moved += 1
	assert_int(moved).is_equal(before.size())


func test_host_sends_each_hero_frames_once_per_tick() -> void:
	# Arrange : un serveur factice avec deux héros qui ont joué 3 ticks (le second attend au 2e tick)
	var server := Node.new()
	var heroes: Array = []
	for slot: int in [1, 3]:
		var h := Node.new()
		h.set_script(load("res://tests/integration/net/net_guest_puppets_hero_stub.gd"))
		h.set("slot", slot)
		heroes.append(h)
	server.set_script(load("res://tests/integration/net/net_guest_puppets_server_stub.gd"))
	server.set("list", heroes)
	var rep: RefCounted = HostReplicator.new()
	rep.set("server", server)
	for t in 3:
		heroes[0].set("last_frame", InputFrame.make(t, Vector2.UP, 0.0, InputFrame.ATTACK if t == 1 else 0))
		if t != 1:
			heroes[1].set("last_frame", InputFrame.make(t, Vector2.DOWN, 0.0, 0))
		rep.call("capture_frames")
	# Act
	rep.call("_frames_events", 42)
	var events: Array = rep.get("_events")
	# Assert : un E_FRAMES valide par héros, trames dans l'ordre, la dernière datée du tick de l'envoi
	assert_int(events.size()).is_equal(2)
	for e: Array in events:
		assert_bool(EventBatch.valid(e)).is_true()
		assert_int(int(e[2])).is_equal(42)
	var first: Array = InputChannel.decode(events[0][3])
	assert_int(first.size()).is_equal(3)
	assert_bool((first[1] as RefCounted).call("has", InputFrame.ATTACK)).is_true()
	assert_int(int((first[2] as RefCounted).get("tick"))).is_equal(42)
	assert_int(InputChannel.decode(events[1][3]).size()).is_equal(2)
	for h: Node in heroes:
		h.free()
	server.free()
