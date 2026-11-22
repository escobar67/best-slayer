extends GdUnitTestSuite
## Couvre : plan multijoueur E19b (prédiction du Fantassin de l'invité, ADR-0015 point 6). Deux VRAIS héros dans un
## décor d'essai (sol, mur, caisses basses) : celui de l'hôte reçoit les trames de l'invité par le canal d'entrées
## (`InputChannel`, 3 trames par paquet, tampon de gigue), celui de l'invité est prédit et reçoit les accusés de l'hôte.
## Le lien est simulé en ticks : 50 ms dans chaque sens (ping 100 ms), 2 % des paquets perdus (graine fixe, un par un ou
## en rafales de 3 à 8) et un gel de l'invité de 4 ticks tous les 97 ticks.
## Critères : le héros de l'invité bouge au tick même de l'entrée ; écart moyen prédit / confirmé < 10 cm ; aucune
## correction visible (> 0,5 m) hors recul ; après un recul reçu chez l'hôte, l'invité le rejoint.

const PlayerScene := preload("res://src/gameplay/player/player.tscn")
const InputChannel := preload("res://src/net/input_channel.gd")
const Prediction := preload("res://src/net/prediction.gd")
const ScriptedInput := preload("res://src/gameplay/player/scripted_input.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const MatchServer := preload("res://src/gameplay/match/match_server.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const NetSession := preload("res://src/net/net_session.gd")
const LossModel := preload("res://src/net/loss_model.gd")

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
	var tick := 0
	var to_host: Array = []    # [tick de livraison, paquet]
	var to_guest: Array = []   # [tick de livraison, accusé]
	var depth := [0, 0, 0]
	var guest_moved_at := -1
	var host_got_first_at := -1
	var held := 0
	var cfg: Dictionary = GameData.get_domain("net")
	## Perte des paquets d'entrées : un par un (2 %) ou en rafales de 3 à 8 (Gilbert-Elliott, 2 % en moyenne).
	var input_loss: RefCounted = LossModel.new(LOSS, false, 3, 8, 19)
	var ack_loss: RefCounted = LossModel.new(LOSS, false, 3, 8, 23)

	func _enter_tree() -> void:
		process_physics_priority = -50

	func send_frame(frame: RefCounted) -> void:
		var packet: PackedByteArray = tx.call("push", frame)
		# Gel de l'invité tous les STALL_EVERY ticks (image longue) : ses trames partent d'un coup STALL_TICKS plus tard,
		# le tampon de l'hôte se vide et son héros doit attendre
		var due := tick + ONE_WAY_TICKS
		if tick % STALL_EVERY < STALL_TICKS:
			due = tick - tick % STALL_EVERY + STALL_TICKS + ONE_WAY_TICKS
		if not bool(input_loss.call("next_lost")):
			to_host.append([due, packet])

	func _physics_process(_delta: float) -> void:
		tick += 1
		while not to_host.is_empty() and int(to_host[0][0]) <= tick:
			rx.call("receive", to_host.pop_front()[1])
		while not to_guest.is_empty() and int(to_guest[0][0]) <= tick:
			guest.call("queue_net_ack", Prediction.decode_ack(to_guest.pop_front()[1]))
		# Accusé de l'état du héros de l'hôte APRÈS son pas précédent (comme NetSession._send_acks)
		if tick % ACK_EVERY == 0 and not bool(ack_loss.call("next_lost")):
			var b := host as CharacterBody3D
			to_guest.append([tick + ONE_WAY_TICKS, Prediction.encode_ack(int(host.get("net_input_tick")),
				b.global_position, b.velocity, int(host.get("_stagger_ticks")),
				(Prediction.ACK_FLOOR if b.is_on_floor() else 0) | (Prediction.ACK_CONNECTED if bool(host.get("_dash_strike_connected")) else 0),
				float(depth[0]) / maxf(float(depth[1]), 1.0), int(depth[2]), int(host.get("_combo_step")),
				int(host.get("_dash_cd_ticks")), int(host.get("_skill_cd_ticks")), int(host.call("net_lock_ticks")),
				int(host.get("_ult_windup_ticks")))])
			depth = [0, 0, 0]
		# Même règle que l'hôte (NetSession.host_inputs) : attente sans trame, rattrapage après une rafale
		var step := NetSession.host_inputs(rx, host_got_first_at >= 0, held, cfg)
		held = int(step["held"])
		for f: RefCounted in step["frames"]:
			if host_got_first_at < 0:
				host_got_first_at = tick
			host.call("submit_frame", MatchServer.sanitize_frame(f, tick))
		host.set("net_hold", bool(step["hold"]))
		host.set("net_extra_step", bool(step["extra"]))
		depth = [int(depth[0]) + int(rx.call("pending")), int(depth[1]) + 1,
			int(depth[2]) + (1 if (step["frames"] as Array).is_empty() else 0)]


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
	Rng.authority_override = -1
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


func test_guest_adopts_host_combo_step_and_cooldowns_once() -> void:
	# Arrange : l'invité avait noté au tick 9000 le coup 0 et 10 ticks de recharge ; il est maintenant au coup 1, 5 ticks.
	# Aucun pas simulé pendant l'essai (budget de ticks négatif) : seul l'accusé agit.
	var pred: RefCounted = guest_hero.get("prediction")
	var at := guest_hero.global_position
	pred.call("record", 9000, Vector3.ZERO, true, at, 0, 10, 50)
	pred.call("record", 9001, Vector3.ZERO, true, at, 1, 9, 49)
	guest_hero.set("_combo_step", 1)
	guest_hero.set("_dash_cd_ticks", 5)
	guest_hero.set("_skill_cd_ticks", 20)
	guest_hero.set("_tick_budget", -5.0)
	# L'hôte : deux coups d'avance, 4 ticks de recharge du dash et 30 de la compétence en plus ; le même accusé deux fois
	# (héros de l'hôte en attente)
	var ack := Prediction.decode_ack(Prediction.encode_ack(9000, at, Vector3.ZERO, 0, Prediction.ACK_FLOOR, 2.0, 0, 2, 14, 80))
	# Act
	guest_hero.call("queue_net_ack", ack)
	guest_hero.call("queue_net_ack", ack.duplicate())
	await get_tree().physics_frame
	# Assert : recalé une seule fois, et l'historique suit
	assert_int(int(guest_hero.get("_combo_step"))).is_equal(0)   # (1 + 2) modulo 3
	assert_int(int(guest_hero.get("_dash_cd_ticks"))).is_equal(9)
	assert_int(int(guest_hero.get("_skill_cd_ticks"))).is_equal(50)
	assert_array(pred.call("discrete_at", 9001)).is_equal([0, 13, 79, 0, -1])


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


func test_input_losses_in_bursts_of_up_to_eight_packets_keep_prediction_exact() -> void:
	# Arrange : pertes des paquets d'entrées en rafales de 3 à 8 (6 % en moyenne : plusieurs rafales en 8 s)
	link.input_loss = LossModel.new(0.06, true, 3, 8, 7)
	# Act
	await _ticks(480)
	var pred: RefCounted = guest_hero.get("prediction")
	var c: Dictionary = pred.get("counters")
	print("PREDICTION rafales ", c, " rafales=", link.input_loss.get("bursts"), " perdus=", link.input_loss.get("lost"))
	# Assert : 9 trames par paquet couvrent chaque rafale, l'hôte attend puis rattrape : aucune déviation
	assert_int(int(link.input_loss.get("bursts"))).is_greater(2)
	assert_float(float(pred.call("mean_error"))).is_less(0.0001)
	assert_int(int(c["snaps"])).is_equal(0)


func test_predicted_guest_launches_its_skill_without_authority() -> void:
	# Arrange (E19, compétence et ultime) : ce poste n'a pas l'autorité, comme un invité
	Rng.authority_override = 0
	guest_hero.set("_skill_cooldown_left", 0.0)
	# Act
	guest_hero.call("_use_skill")
	# Assert : la compétence part tout de suite chez lui (prédiction), l'hôte en décidera les effets
	assert_float(float(guest_hero.get("_skill_cooldown_left"))).is_greater(0.0)


func test_host_lock_is_adopted_and_a_shorter_one_ends_through_its_last_tick() -> void:
	# Arrange : au tick 9200, l'invité n'était pas bloqué, l'hôte l'était (percée ratée chez lui : 6 ticks)
	var pred: RefCounted = guest_hero.get("prediction")
	var at := guest_hero.global_position
	pred.call("record", 9200, Vector3.ZERO, true, at, -1, 0, 0, Vector3.ZERO, Vector3.ZERO, 0)
	guest_hero.set("_strike_recover", 0)
	guest_hero.set("_plunge_recover", 0)
	guest_hero.set("_tick_budget", -5.0)
	# Act
	guest_hero.call("queue_net_ack", Prediction.decode_ack(Prediction.encode_ack(9200, at, Vector3.ZERO, 0,
		Prediction.ACK_FLOOR, 2.0, 0, -1, 0, 0, 6)))
	await get_tree().physics_frame
	var adopted := int(guest_hero.get("_strike_recover"))
	# Arrange : l'inverse, l'invité bloqué 10 ticks, l'hôte plus du tout
	pred.call("record", 9300, Vector3.ZERO, true, at, -1, 0, 0, Vector3.ZERO, Vector3.ZERO, 10)
	guest_hero.set("_strike_recover", 10)
	guest_hero.set("_tick_budget", -5.0)
	guest_hero.call("queue_net_ack", Prediction.decode_ack(Prediction.encode_ack(9300, at, Vector3.ZERO, 0,
		Prediction.ACK_FLOOR, 2.0, 0, -1, 0, 0, 0)))
	await get_tree().physics_frame
	# Assert
	assert_int(adopted).is_equal(6)
	assert_int(int(guest_hero.get("_strike_recover"))).is_equal(1)   # la fin de la percée passe par son dernier tick


func test_host_gauge_does_not_refill_right_after_a_local_ultimate() -> void:
	# Arrange : ultime lancé ici il y a un instant ; l'hôte, pas encore informé, dit sa jauge pleine
	guest_hero.set("ult_charge", 0.0)
	guest_hero.set("_ult_local_at", int(guest_hero.get("_sim_tick")))
	# Act
	guest_hero.call("apply_replica_status", 0, 1.0, 0.0, 0.0)
	# Assert
	assert_float(float(guest_hero.get("ult_charge"))).is_equal(0.0)


func test_contact_with_a_live_enemy_replica_is_predicted() -> void:
	# Arrange : une « réplique » vivante à 1 m du trajet, une morte dessus
	var script := GDScript.new()
	script.source_code = "extends Node3D\nvar is_dead := false\n"
	script.reload()
	var live := Node3D.new()
	live.set_script(script)
	live.add_to_group("enemy")
	world.add_child(live)
	live.global_position = Vector3(0.0, 0.0, -21.0)
	var dead := Node3D.new()
	dead.set_script(script)
	dead.set("is_dead", true)
	dead.add_to_group("enemy")
	world.add_child(dead)
	dead.global_position = Vector3(0.0, 0.0, -30.0)
	# Act / Assert : rayon 0,9 + marge 0,45 couvre 1 m, pas 2 m ; un ennemi mort ne compte pas
	var up := Vector3.UP * 0.9
	assert_bool(bool(guest_hero.call("predicted_contact", Vector3(1.0, 0.0, -20.0) + up, Vector3(1.0, 0.0, -22.0) + up, 0.9))).is_true()
	assert_bool(bool(guest_hero.call("predicted_contact", Vector3(2.0, 0.0, -20.0) + up, Vector3(2.0, 0.0, -22.0) + up, 0.9))).is_false()
	assert_bool(bool(guest_hero.call("predicted_contact", Vector3(0.0, 0.0, -29.0) + up, Vector3(0.0, 0.0, -31.0) + up, 0.9))).is_false()


func test_ultimate_started_on_host_only_is_started_late_on_guest() -> void:
	# Arrange : au tick 9400, l'invité ne préparait pas d'ultime ; l'hôte si, 20 ticks restants
	var pred: RefCounted = guest_hero.get("prediction")
	var at := guest_hero.global_position
	pred.call("record", 9400, Vector3.ZERO, true, at, -1, 0, 0, Vector3.ZERO, Vector3.ZERO, 0, Vector3.ZERO, -1)
	pred.call("record", 9401, Vector3.ZERO, true, at, -1, 0, 0, Vector3.ZERO, Vector3.ZERO, 0, Vector3.ZERO, -1)
	guest_hero.set("_sim_tick", 9405)
	guest_hero.set("_tick_budget", -5.0)
	var ack := Prediction.decode_ack(Prediction.encode_ack(9400, at, Vector3.ZERO, 0, Prediction.ACK_FLOOR, 2.0, 0, -1, 0,
		0, 0, 20))
	# Act : le même accusé deux fois
	guest_hero.call("queue_net_ack", ack)
	guest_hero.call("queue_net_ack", ack.duplicate())
	await get_tree().physics_frame
	var windup := int(guest_hero.get("_ult_windup_ticks"))
	# L'ultime lancé ici est fini ; l'accusé du tick suivant (noté ici avant le départ tardif) ne le relance pas
	guest_hero.set("_ult_windup_ticks", -1)
	guest_hero.set("_tick_budget", -5.0)
	guest_hero.call("queue_net_ack", Prediction.decode_ack(Prediction.encode_ack(9401, at, Vector3.ZERO, 0,
		Prediction.ACK_FLOOR, 2.0, 0, -1, 0, 0, 0, 19)))
	await get_tree().physics_frame
	# Assert : l'ultime part ici aussi, avec la préparation qui reste chez l'hôte (20 − 5 ticks écoulés), une seule fois
	assert_int(windup).is_equal(15)
	assert_int(int(guest_hero.get("_ult_local_at"))).is_equal(9405)
	assert_int(int(guest_hero.get("_ult_windup_ticks"))).is_equal(-1)


func test_gauge_one_step_below_full_becomes_full_when_host_is_full() -> void:
	# Arrange : 254/255 de la jauge ici (8 bits), l'hôte dit pleine
	var top := float(guest_hero.call("ult_max"))
	guest_hero.set("ult_charge", top * 254.0 / 255.0)
	# Act
	guest_hero.call("apply_replica_status", 0, 1.0, 0.0, 0.0)
	# Assert : pleine ici aussi (sinon l'ultime prédit est refusé ici et part chez l'hôte)
	assert_float(float(guest_hero.get("ult_charge"))).is_equal(top)
