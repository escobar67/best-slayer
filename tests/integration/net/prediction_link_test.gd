extends GdUnitTestSuite
## Couvre : plan multijoueur E19b (prédiction du Fantassin de l'invité, ADR-0015 point 6). Deux VRAIS héros dans un
## décor d'essai (sol, mur, caisses basses) : celui de l'hôte reçoit les trames de l'invité par le canal d'entrées
## (`InputChannel`, 3 trames par paquet, tampon de gigue), celui de l'invité est prédit et reçoit les accusés de l'hôte.
## Le lien est simulé en ticks : 50 ms dans chaque sens (ping 100 ms), 2 % des paquets perdus (graine fixe) et un gel de
## l'invité de 4 ticks tous les 97 ticks.
## Critères : le héros de l'invité bouge au tick même de l'entrée ; écart moyen prédit / confirmé < 10 cm ; aucune
## correction visible (> 0,5 m) hors recul ; après un recul reçu chez l'hôte, l'invité le rejoint.

const PlayerScene := preload("res://src/gameplay/player/player.tscn")
const InputChannel := preload("res://src/net/input_channel.gd")
const Prediction := preload("res://src/net/prediction.gd")
const ScriptedInput := preload("res://src/gameplay/player/scripted_input.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const MatchServer := preload("res://src/gameplay/match/match_server.gd")
const GameData := preload("res://src/core/game_data.gd")

## Lien simulé : 3 ticks (50 ms) dans chaque sens, un paquet sur 50 perdu (2 %).
const ONE_WAY_TICKS := 3
const LOSS := 0.02
const ACK_EVERY := 3
## Un gel de 4 ticks de l'invité tous les 97 ticks.
const STALL_EVERY := 97
const STALL_TICKS := 4
const SPAWN := Vector3(0.0, 0.05, 0.0)


## Lien hôte ↔ invité en ticks, piloté avant les héros (priorité −50, comme NetSession).
class Link extends Node:
	var host: Node
	var guest: Node
	var rx: RefCounted
	var tx: RefCounted
	var rng := RandomNumberGenerator.new()
	var tick := 0
	var to_host: Array = []    # [tick de livraison, paquet]
	var to_guest: Array = []   # [tick de livraison, accusé]
	var depth := [0, 0, 0]
	var guest_moved_at := -1
	var host_got_first_at := -1

	func _enter_tree() -> void:
		process_physics_priority = -50

	func send_frame(frame: RefCounted) -> void:
		var packet: PackedByteArray = tx.call("push", frame)
		# Gel de l'invité tous les STALL_EVERY ticks (image longue) : ses trames partent d'un coup STALL_TICKS plus tard,
		# le tampon de l'hôte se vide et son héros doit attendre
		var due := tick + ONE_WAY_TICKS
		if tick % STALL_EVERY < STALL_TICKS:
			due = tick - tick % STALL_EVERY + STALL_TICKS + ONE_WAY_TICKS
		if rng.randf() >= LOSS:
			to_host.append([due, packet])

	func _physics_process(_delta: float) -> void:
		tick += 1
		while not to_host.is_empty() and int(to_host[0][0]) <= tick:
			rx.call("receive", to_host.pop_front()[1])
		while not to_guest.is_empty() and int(to_guest[0][0]) <= tick:
			guest.call("queue_net_ack", Prediction.decode_ack(to_guest.pop_front()[1]))
		# Accusé de l'état du héros de l'hôte APRÈS son pas précédent (comme NetSession._send_acks)
		if tick % ACK_EVERY == 0 and rng.randf() >= LOSS:
			var b := host as CharacterBody3D
			to_guest.append([tick + ONE_WAY_TICKS, Prediction.encode_ack(int(host.get("net_input_tick")),
				b.global_position, b.velocity, int(host.get("_stagger_ticks")),
				Prediction.ACK_FLOOR if b.is_on_floor() else 0, float(depth[0]) / maxf(float(depth[1]), 1.0), int(depth[2]),
				int(host.get("_combo_step")), int(host.get("_dash_cd_ticks")))])
			depth = [0, 0, 0]
		rx.set("buffer_ticks", 8)   # net.json > prediction_jitter_buffer_ticks
		var f: RefCounted = rx.call("pop")
		if f != null:
			if host_got_first_at < 0:
				host_got_first_at = tick
			host.call("submit_frame", MatchServer.sanitize_frame(f, tick))
		# Sans trame, le héros de l'hôte attend (NetSession._host_tick), une fois sa première trame reçue
		host.set("net_hold", f == null and host_got_first_at >= 0)
		depth = [int(depth[0]) + int(rx.call("pending")), int(depth[1]) + 1, int(depth[2]) + (1 if f == null else 0)]


var world: Node3D
var link: Link
var host_hero: CharacterBody3D
var guest_hero: CharacterBody3D
var bot: RefCounted


func _box(center: Vector3, size: Vector3) -> void:
	var sb := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	cs.shape = shape
	sb.add_child(cs)
	sb.position = center
	world.add_child(sb)


func _hero(predicted: bool) -> CharacterBody3D:
	var h := PlayerScene.instantiate() as CharacterBody3D
	h.set("is_local", false)
	h.set("replica", predicted)
	h.position = SPAWN
	world.add_child(h)
	return h


func before_test() -> void:
	world = Node3D.new()
	add_child(world)
	_box(Vector3(0.0, -0.5, 0.0), Vector3(80.0, 1.0, 80.0))   # sol
	_box(Vector3(9.0, 1.5, -6.0), Vector3(1.0, 3.0, 8.0))      # mur sur le cercle du bot
	for c in [Vector3(-8.0, 0.3, -9.0), Vector3(-4.0, 0.3, -17.0), Vector3(4.0, 0.3, -18.0)]:
		_box(c, Vector3(2.0, 0.6, 1.2))                         # caisses basses
	host_hero = _hero(false)
	guest_hero = _hero(true)
	link = Link.new()
	link.rng.seed = 19
	link.host = host_hero
	link.guest = guest_hero
	link.rx = InputChannel.Receiver.new()
	link.tx = InputChannel.Sender.new()
	world.add_child(link)
	await get_tree().physics_frame
	guest_hero.call("enable_prediction", GameData.get_domain("net"))
	bot = ScriptedInput.new()
	bot.set("move", Vector2(0.6, -0.8))   # diagonale du stick : la direction passe par l'arrondi 8 bits du réseau
	# Le bot, plus un saut tous les 50 ticks : marche, saut, dash, attaques qui déplacent (pas d'ultime : jauge vide)
	guest_hero.set("frame_source", func() -> RefCounted:
		var f: RefCounted = bot.call("next_frame")
		if int(f.get("tick")) % 50 == 25:
			f.set("buttons", int(f.get("buttons")) | InputFrame.JUMP)
		return f)
	guest_hero.connect("replica_frame", link.send_frame)
	var start := guest_hero.global_position
	await get_tree().physics_frame
	await get_tree().physics_frame
	if link.guest_moved_at < 0 and guest_hero.global_position.distance_to(start) > 0.001:
		link.guest_moved_at = link.tick


func after_test() -> void:
	if is_instance_valid(world):
		world.queue_free()
	await get_tree().process_frame


func _ticks(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func test_predicted_guest_moves_on_input_tick_and_stays_within_ten_centimetres() -> void:
	# Arrange : avant_test a lancé le bot (2 ticks)
	# Act : 8 s de jeu sous 100 ms / 2 %
	await _ticks(480)
	var pred: RefCounted = guest_hero.get("prediction")
	var c: Dictionary = pred.get("counters")
	print("PREDICTION ", c, " moyenne=", pred.call("mean_error"), " dilatation=", pred.get("dilation"),
		" bougé=", link.guest_moved_at, " 1re trame hôte=", link.host_got_first_at)
	# Assert
	assert_int(link.guest_moved_at).is_greater_equal(0)            # l'invité a bougé avant toute trame chez l'hôte
	assert_int(link.host_got_first_at).is_greater(link.guest_moved_at)
	assert_int(int(c["acks"])).is_greater(100)
	assert_float(float(pred.call("mean_error"))).is_less(0.10)
	assert_int(int(c["snaps"])).is_equal(0)
	# Même calcul des deux côtés (trame lue comme l'hôte la lira), et le héros de l'hôte attend une trame en retard :
	# prédiction exacte au millimètre, (presque) jamais de rejeu
	assert_float(float(pred.call("mean_error"))).is_less(0.0001)
	assert_int(int(c["replays"])).is_less_equal(1)
	assert_float(guest_hero.global_position.distance_to(host_hero.global_position)).is_less(6.0)   # même partie


func test_knockback_decided_by_host_is_joined_by_predicted_guest() -> void:
	# Arrange : 3 s de jeu
	await _ticks(180)
	var max_before := float((guest_hero.get("prediction") as RefCounted).get("counters")["err_max"])
	# Act : chez l'hôte seulement, un coup recule le héros de 12 m/s et l'étourdit (comme `on_damage`)
	host_hero.call("apply_knockback", Vector3(1.0, 0.0, 0.3), 12.0)
	host_hero.velocity.y = 3.0
	host_hero.call("apply_stagger", 15)
	await _ticks(120)
	var pred: RefCounted = guest_hero.get("prediction")
	var c: Dictionary = pred.get("counters")
	var errors_before := int(c["err_n"])
	var sum_before := float(c["err_sum"])
	await _ticks(60)
	print("PREDICTION recul ", c)
	# Assert : le recul a été rejoué chez l'invité, sans saut visible, et les accusés suivants concordent
	assert_int(int(c["knockbacks"]) + int(c["smooth"])).is_greater(0)
	assert_int(int(c["snaps"])).is_equal(0)
	# Le recul est rejoué dès le premier accusé qui l'annonce : les suivants ne trouvent plus d'écart notable
	assert_float(float(c["err_max"])).is_less(maxf(max_before, 0.25))
	var recent := (float(c["err_sum"]) - sum_before) / maxf(float(int(c["err_n"]) - errors_before), 1.0)
	assert_float(recent).is_less(0.05)


func test_remote_hero_attacks_where_its_frame_looks() -> void:
	# Arrange : héros piloté par des trames (invité chez l'hôte), caméra du joueur tournée de 1,2 rad
	var yaw := 1.2
	# Act
	host_hero.call("submit_frame", MatchServer.sanitize_frame(InputFrame.make(0, Vector2.ZERO, yaw, InputFrame.ATTACK), 1))
	await _ticks(2)
	# Assert : l'attaque part dans la direction de la trame, pas vers le pivot immobile de l'hôte
	var expected := Vector3.FORWARD.rotated(Vector3.UP, yaw)
	assert_vector(host_hero.get("_attack_dir") as Vector3).is_equal_approx(expected, Vector3.ONE * 0.001)


func test_guest_adopts_host_combo_step_and_dash_cooldown_once() -> void:
	# Arrange : l'invité avait noté au tick 9000 le coup 0 et 10 ticks de recharge ; il est maintenant au coup 1, 5 ticks.
	# Aucun pas simulé pendant l'essai (budget de ticks négatif) : seul l'accusé agit.
	var pred: RefCounted = guest_hero.get("prediction")
	var at := guest_hero.global_position
	pred.call("record", 9000, Vector3.ZERO, true, at, 0, 10)
	pred.call("record", 9001, Vector3.ZERO, true, at, 1, 9)
	guest_hero.set("_combo_step", 1)
	guest_hero.set("_dash_cd_ticks", 5)
	guest_hero.set("_tick_budget", -5.0)
	# L'hôte : deux coups d'avance, 4 ticks de recharge en plus ; le même accusé deux fois (héros de l'hôte en attente)
	var ack := Prediction.decode_ack(Prediction.encode_ack(9000, at, Vector3.ZERO, 0, Prediction.ACK_FLOOR, 2.0, 0, 2, 14))
	# Act
	guest_hero.call("queue_net_ack", ack)
	guest_hero.call("queue_net_ack", ack.duplicate())
	await get_tree().physics_frame
	# Assert : recalé une seule fois, et l'historique suit
	assert_int(int(guest_hero.get("_combo_step"))).is_equal(0)   # (1 + 2) modulo 3
	assert_int(int(guest_hero.get("_dash_cd_ticks"))).is_equal(9)
	assert_array(pred.call("discrete_at", 9001)).is_equal([0, 13])


func test_no_combo_on_host_and_last_step_on_guest_leave_combo_untouched() -> void:
	# Arrange : « aucun coup » (−1) chez l'hôte et « dernier coup » (2) noté chez l'invité donnent le même coup suivant
	var pred: RefCounted = guest_hero.get("prediction")
	var at := guest_hero.global_position
	pred.call("record", 9100, Vector3.ZERO, true, at, 2, 0)
	guest_hero.set("_combo_step", -1)
	guest_hero.set("_tick_budget", -5.0)
	# Act
	guest_hero.call("queue_net_ack", Prediction.decode_ack(Prediction.encode_ack(9100, at, Vector3.ZERO, 0,
		Prediction.ACK_FLOOR, 2.0, 0, -1, 0)))
	await get_tree().physics_frame
	# Assert : rien à recaler
	assert_int(int(guest_hero.get("_combo_step"))).is_equal(-1)
