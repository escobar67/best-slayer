extends GdUnitTestSuite
## Plan multijoueur E13, E15, E16 (ADR-0015 points 5 et 9) : la VRAIE arène d'un invité (aucune autorité) reçoit le monde
## de l'hôte par ReplicaWorld, avec les mêmes lots d'événements et instantanés que le réseau. Chaque genre d'ennemi et un
## boss apparaissent (vraies scènes, sans IA ni collision) là où l'hôte les met ; coups, mort et retrait se jouent sur la
## réplique ; gemmes, orbes et butin vont et viennent ; le HUD suit la vague et les éliminations ; un instantané ancien
## est jeté ; l'empreinte d'état concorde ; l'écran de fin s'ouvre. Une partie de 60 s rejouée ainsi ne produit aucune
## erreur (E13a : aucun appel de `Rng.stream` chez l'invité).
## Durée : ≈ 75 s réelles, dont 60 s pour la partie longue.

const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const ReplicaWorld := preload("res://src/net/replica_world.gd")
const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")
const HudExtra := preload("res://src/ui/hud_extra.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const XpGemScript := preload("res://src/gameplay/progression/xp_gem.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")

## Genres de la liste blanche : Faucheur, Tireur, Tank, Pétard, puis le Contremaître.
const ENEMY_KINDS: Array[int] = [1, 2, 3, 4]
const BOSS_KIND := 5
const BOSS_HP := 900.0
const ENEMY_HP := 40.0
## Ticks entre deux instantanés (20 par seconde).
const PERIOD := 3
const POS_TOLERANCE := 0.05
const LONG_S := 60
## Loin des héros (aucune gemme attirée par un héros réplique pendant le test).
const FAR := Vector3(20.0, 0.5, 20.0)

var fixture: RefCounted
var arena: Node
var catcher: CoopFixture.ErrorCatcher
var world: RefCounted
## État de l'hôte simulé : id → {"kind", "pos", "hp" (part des PV max), "state", "dead"}.
var host := {}
var tick := 0


func before_test() -> void:
	fixture = CoopFixture.new()
	fixture.call("begin", [{"slot": 1, "hero_id": "breche", "is_local": false, "bot": false},
		{"slot": 2, "hero_id": "fantassin", "is_local": true, "bot": false}], "coop")
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	Rng.begin_match(CoopFixture.SEED)
	Rng.authority_override = 0
	host = {}
	tick = 600


func after_test() -> void:
	Rng.authority_override = -1
	OS.remove_logger(catcher)
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


## Charge l'arène de l'invité et branche un ReplicaWorld sur elle (comme NetSession.attach_arena).
func _load() -> void:
	arena = (load(CoopFixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	var in_arena := func() -> Array:
		return get_tree().get_nodes_in_group("player").filter(func(h: Node) -> bool: return arena.is_ancestor_of(h))
	for i in 60:
		var list: Array = in_arena.call()
		if list.size() == 2 and list.all(func(h: Node) -> bool: return bool(h.get("replica"))):
			break
		await get_tree().physics_frame
	await get_tree().physics_frame
	world = ReplicaWorld.new()
	world.call("attach", arena, arena.get_node("WaveManager"), arena.get_node("MatchServer"), in_arena.call(),
		GameData.get_domain("net"))


func _spawn(id: int, kind: int, pos: Vector3) -> Array:
	host[id] = {"kind": kind, "pos": pos, "hp": 1.0, "state": 0, "dead": false}
	return [EventBatch.E_ENEMY, id, kind, pos, BOSS_HP if kind == BOSS_KIND else ENEMY_HP, false, "", "", 1.0]


## Empreinte de l'hôte simulé (ennemis vivants, PV quantifiés), comme HostReplicator.build.
func _host_hash() -> int:
	var pairs: Array = []
	for id: int in host:
		if not bool(host[id]["dead"]):
			pairs.append([id, SnapshotCodec.hp_q(float(host[id]["hp"]))])
	return SnapshotCodec.fingerprint(pairs)


## Un envoi de l'hôte : lot d'événements du tick puis instantané (avec l'empreinte si `with_hash`), puis `PERIOD` ticks
## de placement des répliques (NetSession._physics_process).
func _send(events: Array = [], hits := PackedByteArray(), with_hash := false) -> void:
	tick += PERIOD
	var entities: Array = []
	for id: int in host:
		var e: Dictionary = host[id]
		if not bool(e["dead"]):
			entities.append({"id": id, "pos": e["pos"], "yaw": 0.5, "hp_ratio": e["hp"], "state": e["state"]})
	var heroes: Array = [{"slot": 1, "pos": Vector3(-2.0 + 0.01 * float(tick % 200), 0.0, 3.0), "yaw": 0.0, "hp": 120.0,
		"hp_max": 140.0, "flags": 0}, {"slot": 2, "pos": Vector3(2.0, 0.0, 3.0), "yaw": 0.0, "hp": 100.0, "hp_max": 100.0,
		"flags": 0}]
	world.call("on_events", tick, hits, events)
	world.call("on_snapshot", SnapshotCodec.encode(tick, heroes, entities, _host_hash() if with_hash else -1),
		Time.get_ticks_msec())
	for i in PERIOD:
		await get_tree().physics_frame
		world.call("process", 1.0 / 60.0, Time.get_ticks_msec())


## Envoie `count` fois sans rien changer (l'interpolation rejoint le dernier état).
func _settle(count := 10) -> void:
	for i in count:
		await _send()


func _hud_extra() -> Node:
	for n in arena.find_children("*", "", true, false):
		if n.get_script() == HudExtra:
			return n
	return null


func test_every_enemy_kind_and_the_boss_appear_where_the_host_puts_them() -> void:
	# Arrange
	await _load()
	var events: Array = []
	for i in ENEMY_KINDS.size():
		events.append(_spawn(10 + i, ENEMY_KINDS[i], Vector3(-6.0 + 4.0 * i, 0.0, -8.0)))
	events.append(_spawn(20, BOSS_KIND, Vector3(0.0, 0.0, -16.0)))
	var bosses: Array = []
	arena.get_node("WaveManager").connect("boss_spawned", func(b: Node) -> void: bosses.append(b))
	# Act : 1 s de marche chez l'hôte, puis l'arrêt
	await _send(events)
	for step in 20:
		for id: int in host:
			host[id]["pos"] = (host[id]["pos"] as Vector3) + Vector3(0.1, 0.0, 0.05)
		await _send()
	await _settle()
	# Assert : vraies scènes, au bon endroit, sans IA (aucune collision), PV de l'hôte
	for id: int in host:
		var n := world.call("entity", id) as Node3D
		assert_object(n).is_not_null()
		assert_bool(arena.is_ancestor_of(n)).is_true()
		assert_str(n.scene_file_path).is_equal(EventBatch.SCENES[int(host[id]["kind"])])
		assert_float(n.global_position.distance_to(host[id]["pos"])).is_less_equal(POS_TOLERANCE)
		assert_int((n as CollisionObject3D).collision_layer).is_equal(0)
		assert_bool(n.is_in_group("enemy")).is_true()
	assert_float(float((world.call("entity", 20) as Node).get("health"))).is_equal_approx(BOSS_HP, 0.5)
	assert_array(bosses).is_equal([world.call("entity", 20)])
	assert_bool(bool((_hud_extra().get("_boss_box") as Control).visible)).is_true()
	assert_array(catcher.errors).is_empty()


func test_hits_kill_and_removal_play_on_the_replica() -> void:
	# Arrange
	await _load()
	await _send([_spawn(30, 1, Vector3(4.0, 0.0, -6.0))])
	var replica := world.call("entity", 30) as Node
	var shown: Array = []
	var on_hit := func(p: RefCounted, target: Object) -> void:
		if target == replica:
			shown.append([int(p.get("final_damage")), str(p.get("type")), bool(p.get("is_crit")), int(p.get("attacker_slot"))])
	Combat.events().damage_taken.connect(on_hit)
	# Act 1 : un coup critique de feu du héros 2, l'ennemi à moitié de ses PV
	var hits := PackedByteArray()
	EventBatch.pack_hit(hits, 30, 18, "feu", EventBatch.with_attacker(EventBatch.HIT_CRIT | EventBatch.HIT_HERO_TEAM, 2),
		Vector3(4.0, 1.0, -5.0))
	host[30]["hp"] = 0.5
	await _send([], hits)
	var half := float(replica.get("health"))
	# Act 2 : tué par le héros 1, puis retiré par l'hôte
	host[30]["dead"] = true
	await _send([[EventBatch.E_KILL, 30, -1, EventBatch.KILL_HIT]])
	var dead_on_kill := bool(replica.get("is_dead"))
	await _send([[EventBatch.E_GONE, 30]])
	for i in 30:
		await get_tree().physics_frame
	Combat.events().damage_taken.disconnect(on_hit)
	# Assert
	assert_array(shown).is_equal([[18, "feu", true, 2]])
	assert_float(half).is_equal_approx(ENEMY_HP * 0.5, 0.01)
	assert_bool(dead_on_kill).is_true()
	assert_bool(is_instance_valid(replica)).is_false()
	assert_int(int(world.call("replica_count"))).is_equal(0)
	assert_array(catcher.errors).is_empty()


func test_gems_shots_and_loot_come_and_go_with_the_host() -> void:
	# Arrange
	await _load()
	# Act
	await _send([[EventBatch.E_GEM, 40, FAR, 3], [EventBatch.E_SHOT, 41, FAR + Vector3(0, 1, 0), Vector3.LEFT, 1.0, 0.3,
		"acide", 9.0, false], [EventBatch.E_LOOT, 42, FAR + Vector3(2, 0, 0), "ferraille", 2, 2]])
	var gem := world.call("entity", 40) as Node
	var shot := world.call("entity", 41) as Node
	var loot := world.call("entity", 42) as Node
	var made := [gem != null and gem.get_script() == XpGemScript, shot != null and shot.get_script() == ProjectileScript,
		loot != null and arena.is_ancestor_of(loot)]
	await _send([[EventBatch.E_GONE, 40], [EventBatch.E_GONE, 41], [EventBatch.E_GONE, 42]])
	await get_tree().process_frame
	# Assert
	assert_array(made).is_equal([true, true, true])
	assert_bool(is_instance_valid(gem) or is_instance_valid(shot) or is_instance_valid(loot)).is_false()
	assert_int(int(world.call("replica_count"))).is_equal(0)
	assert_array(catcher.errors).is_empty()


func test_an_old_snapshot_is_dropped_and_moves_nothing() -> void:
	# Arrange
	await _load()
	await _send([_spawn(50, 3, Vector3(1.0, 0.0, -4.0))])
	await _settle(4)
	var replica := world.call("entity", 50) as Node3D
	var before := replica.global_position
	var stale := SnapshotCodec.encode(tick - PERIOD, [], [{"id": 50, "pos": Vector3(30.0, 0.0, 30.0), "hp_ratio": 0.1}])
	# Act
	var applied := bool(world.call("on_snapshot", stale, Time.get_ticks_msec()))
	for i in 6:
		await get_tree().physics_frame
		world.call("process", 1.0 / 60.0, Time.get_ticks_msec())
	# Assert
	assert_bool(applied).is_false()
	assert_int(int((world.get("counters") as Dictionary)["old"])).is_equal(1)
	assert_vector(replica.global_position).is_equal_approx(before, Vector3.ONE * POS_TOLERANCE)
	assert_float(float(replica.get("health"))).is_equal_approx(ENEMY_HP, 0.01)


func test_guest_hud_follows_the_host_wave_and_kills() -> void:
	# Arrange
	await _load()
	var hud := arena.get_node("HUD")
	# Act : vague 3 sur 8, 17 éliminations, combat
	await _send([[EventBatch.E_STATUS, tick + PERIOD, 1, 3, 8, 17, 0, -1, 0, 0]])
	# Assert
	assert_str((hud.get("kills_label") as Label).text).is_equal(hud.call("kills_display", 17))
	assert_str((hud.get("wave_label") as Label).text).is_equal(HudModel.wave_text(3, 8))
	assert_int(int(arena.get_node("MatchServer").get("kills"))).is_equal(17)
	assert_array(catcher.errors).is_empty()


func test_end_of_match_opens_the_end_screen_on_the_guest() -> void:
	# Arrange
	await _load()
	var server := arena.get_node("MatchServer")
	# Act
	world.call("end", MatchMath.Outcome.DEFEAT, "lost", "team_wiped")
	await get_tree().process_frame
	# Assert
	assert_int(int(server.get("outcome"))).is_equal(MatchMath.Outcome.DEFEAT)
	var screen: Node = arena.get_node("HUD").get("end_screen")
	assert_object(screen).is_not_null()
	assert_bool(server.has_meta(&"online_match")).is_true()
	# Partie en ligne : « Rejouer ensemble » (retour au salon) et le hub qui quitte le salon (test du 2026-11-22)
	assert_str((screen.get("replay_button") as Button).text).is_equal(tr("end.replay_together"))
	assert_str((screen.get("hub_button") as Button).text).is_equal(tr("end.leave_to_hub"))
	assert_array(catcher.errors).is_empty()


func test_guest_arena_replays_sixty_seconds_of_host_world_without_error() -> void:
	# Arrange
	await _load()
	var next_id := 100
	var dying: Array = []   # [id, tick du retrait]
	var gems: Array = []
	var shown_max := 0
	# Act : 60 s de partie de l'hôte, 20 envois par seconde
	for step in LONG_S * 20:
		var events: Array = []
		var hits := PackedByteArray()
		if step % 10 == 0 and host.size() < 40:   # deux apparitions par seconde, tous genres
			events.append(_spawn(next_id, ENEMY_KINDS[next_id % ENEMY_KINDS.size()], Vector3(float(next_id % 9) * 2.0 - 8.0,
				0.0, -12.0)))
			next_id += 1
		if step == 600:
			events.append(_spawn(next_id, BOSS_KIND, Vector3(0.0, 0.0, -18.0)))
			next_id += 1
		for id: int in host:
			var e: Dictionary = host[id]
			if bool(e["dead"]):
				continue
			e["pos"] = (e["pos"] as Vector3) + Vector3(0.0, 0.0, 0.04).rotated(Vector3.UP, float(id))
			if (step + id) % 7 == 0:
				e["hp"] = maxf(float(e["hp"]) - 0.25, 0.0)
				EventBatch.pack_hit(hits, id, 10, "physique", EventBatch.HIT_HERO_TEAM, e["pos"])
			if float(e["hp"]) <= 0.0:
				e["dead"] = true
				events.append([EventBatch.E_KILL, id, -1 - (id % 2), EventBatch.KILL_HIT])
				events.append([EventBatch.E_GEM, next_id, FAR, 1])
				gems.append([next_id, step + 20])
				dying.append([id, step + 20])
				next_id += 1
		if step % 15 == 0:
			events.append([EventBatch.E_SHOT, next_id, FAR, Vector3.FORWARD, 1.0, 0.3, "acide", 0.5, false])
			gems.append([next_id, step + 10])
			next_id += 1
			events.append([EventBatch.E_HERO, 1, EventBatch.HERO_ATTACK, step % 3])
		for list: Array in [dying, gems]:
			for pair: Array in list.duplicate():
				if int(pair[1]) <= step:
					events.append([EventBatch.E_GONE, int(pair[0])])
					list.erase(pair)
					host.erase(int(pair[0]))
		if step % 10 == 0:
			events.append([EventBatch.E_STATUS, tick + PERIOD, 1, 1 + step / 240, 8, next_id - 100, step % 9, -1, 0, 0])
		await _send(events, hits, (tick + PERIOD) % 60 == 0)
		shown_max = maxi(shown_max, int(world.call("replica_count")))
	# Assert
	var c: Dictionary = world.get("counters")
	assert_array(catcher.errors).is_empty()
	assert_int(int(c["hash_diff"])).is_equal(0)
	assert_int(int(c["hash_ok"])).is_greater_equal(LONG_S - 1)
	assert_int(int(c["bad_events"])).is_equal(0)
	assert_int(shown_max).is_greater_equal(10)


func test_remote_and_local_heroes_show_the_host_status_gauge_and_cooldowns() -> void:
	# Arrange (E13d) : chez l'hôte, le héros 1 est invulnérable et clignote ; le héros de ce poste (2) a sa jauge
	# d'ultime aux trois quarts, son dash et sa compétence en recharge
	await _load()
	var remote := world.call("hero", 1) as Node
	var mine := world.call("hero", 2) as Node
	var gauges: Array = []
	mine.connect("ultimate_changed", func(v: float, m: float) -> void: gauges.append(v / m))
	var blink := SnapshotCodec.HERO_INVULN | SnapshotCodec.HERO_BLINK
	var heroes: Array = [{"slot": 1, "pos": Vector3(-2.0, 0.0, 3.0), "hp": 90.0, "hp_max": 140.0, "flags": blink},
		{"slot": 2, "pos": Vector3(2.0, 0.0, 3.0), "hp": 100.0, "hp_max": 100.0, "flags": 0, "ult": 0.75, "dash_cd": 0.5,
		"skill_cd": 0.25}]
	# Act
	var seen_hidden := false
	for i in 12:
		tick += PERIOD
		world.call("on_snapshot", SnapshotCodec.encode(tick, heroes, []), Time.get_ticks_msec())
		await get_tree().physics_frame
		seen_hidden = seen_hidden or not (remote.get("body") as Node3D).visible
	# Assert
	assert_bool(bool(remote.call("is_invulnerable"))).is_true()
	assert_bool(seen_hidden).is_true()
	assert_bool(bool(mine.call("is_invulnerable"))).is_false()
	assert_float(float(mine.call("get_dash_cooldown_ratio"))).is_equal_approx(0.5, 0.01)
	assert_float(float(mine.call("get_skill_cooldown_ratio"))).is_equal_approx(0.25, 0.01)
	assert_float(float(gauges.back())).is_equal_approx(0.75, 0.01)
	assert_array(catcher.errors).is_empty()


func test_a_transformation_gained_on_the_host_shows_on_the_remote_hero() -> void:
	# Arrange (E13d) : le héros 1 (Brèche) atteint « Colosse » (famille Vitalité) chez l'hôte
	await _load()
	var remote := world.call("hero", 1) as Node
	var gained: Array = []
	remote.connect("transformation_gained", func(t: Dictionary) -> void: gained.append(str(t.get("id", ""))))
	# Act : l'événement arrive deux fois (renvoi) et une transformation inconnue est ignorée
	await _send([[EventBatch.E_HERO, 1, EventBatch.HERO_TRANSFORM, "colosse"],
		[EventBatch.E_HERO, 1, EventBatch.HERO_TRANSFORM, "colosse"], [EventBatch.E_HERO, 1, EventBatch.HERO_TRANSFORM, "x"]])
	# Assert
	assert_array(gained).is_equal(["colosse"])
	assert_array(remote.get("transformations")).is_equal(["colosse"])
	assert_object(remote.get_node_or_null("AuraTransformations")).is_not_null()
	assert_array(catcher.errors).is_empty()


func test_events_follow_the_delayed_display() -> void:
	# Arrange (relecture 2026-11-22, constat 6) : le monde est montré `interp_delay_ms` en arrière de l'hôte
	await _load()
	await _send([_spawn(60, BOSS_KIND, Vector3(0.0, 0.0, -16.0))])
	var boss := world.call("entity", 60) as Node
	var state_before := int(boss.get("state"))
	var at := Vector3(2.0, 1.0, -4.0)
	var dir := Vector3.FORWARD
	var speed := 12.0
	# Act : une orbe tirée à `at`, et un E_BOSS en avance sur l'instantané
	world.call("on_events", tick + 1, PackedByteArray(), [[EventBatch.E_SHOT, 61, at, dir, speed, 0.3, "acide", 3.0, false],
		[EventBatch.E_BOSS, 60, 3, "pilon", 0.6]])
	var orb := world.call("entity", 61) as Node3D
	var delay_s := float(world.get("delay_ticks")) / 60.0
	# Assert : l'orbe part d'autant plus loin derrière ; l'état du boss vient de l'instantané, pas de l'événement
	assert_float(orb.position.distance_to(at - dir * speed * delay_s)).is_less_equal(0.001)
	assert_int(int(boss.get("state"))).is_equal(state_before)
	assert_str(str(boss.get("_attack"))).is_equal("pilon")
	assert_array(catcher.errors).is_empty()


func test_predicted_hero_does_not_replay_its_own_skill_and_ultimate() -> void:
	# Arrange (E19) : le héros 1 est le héros prédit de ce poste, il a déjà joué ses gestes au tick de l'entrée
	await _load()
	var me := world.call("hero", 1) as Node
	var other := world.call("hero", 2) as Node
	world.set("predicted_slot", 1)
	var mine: Array = []
	var theirs: Array = []
	me.connect("skill_used", func() -> void: mine.append("skill"))
	me.connect("ultimate_used", func() -> void: mine.append("ultimate"))
	if other != null:
		other.connect("skill_used", func() -> void: theirs.append("skill"))
	# Act
	await _send([[EventBatch.E_HERO, 1, EventBatch.HERO_SKILL, 0], [EventBatch.E_HERO, 1, EventBatch.HERO_ULTIMATE, 0],
		[EventBatch.E_HERO, 2, EventBatch.HERO_SKILL, 0]])
	# Assert : rien de rejoué pour le héros prédit ; les autres héros, si
	assert_array(mine).is_empty()
	if other != null:
		assert_array(theirs).is_equal(["skill"])


func test_remote_demain_ultimate_shows_windup_and_release_shards() -> void:
	MatchSettings.players[0]["hero_id"] = "demain_9"
	await _load()
	var hero := world.call("hero", 1) as Node3D
	var effects_root := hero.get_parent()
	var count_shards := func() -> int:
		return effects_root.get_children().filter(func(child: Node) -> bool:
			return child is MeshInstance3D and child.mesh is PrismMesh).size()
	var initial := int(count_shards.call())
	var windup := [EventBatch.E_HERO, 1, EventBatch.HERO_SPECIAL, "demain_ultimate_windup"]
	var release := [EventBatch.E_HERO, 1, EventBatch.HERO_ULTIMATE, 0]

	world.call("on_events", tick, PackedByteArray(), [windup])
	var charged := int(count_shards.call())
	assert_int(charged).is_greater(initial)
	world.call("on_events", tick + 1, PackedByteArray(), [release])
	var released := int(count_shards.call())
	assert_int(released).is_greater(charged)

	world.set("predicted_slot", 1)
	world.call("on_events", tick + 2, PackedByteArray(), [windup, release])
	assert_int(count_shards.call()).is_equal(released)


## Miroir du Débordement minimal : la règle de couleur de barre que lit la réplique.
class BarMirror extends Node:
	const FILL := Color(0.2, 0.4, 0.9)

	func enemy_bar_colors(sender: String) -> Dictionary:
		return {"fill": FILL if sender != "" else Color.GRAY, "trail": Color.WHITE, "empty": Color.BLACK}


func test_debordement_tag_gives_the_replica_its_sender_bar_and_miniboss_size() -> void:
	# Arrange : un miroir sur le gestionnaire de vagues, une Élite simple et un mini-boss envoyé par « rouge » (×1,3)
	await _load()
	var mirror := BarMirror.new()
	arena.add_child(mirror)
	arena.get_node("WaveManager").set("versus_mirror", mirror)
	const SCALE := 1.3
	var plain := [EventBatch.E_ENEMY, 30, 1, FAR, ENEMY_HP, true, "", "", 1.0, EventBatch.ENEMY_PVP, 1.0]
	var boss := [EventBatch.E_ENEMY, 31, 1, FAR + Vector3(2.0, 0.0, 0.0), ENEMY_HP, true, "", "", 1.0,
		EventBatch.ENEMY_PVP | EventBatch.ENEMY_PVP_BY_ROUGE | EventBatch.ENEMY_PVP_MINIBOSS, SCALE]
	host[30] = {"kind": 1, "pos": plain[3], "hp": 1.0, "state": 0, "dead": false}
	host[31] = {"kind": 1, "pos": boss[3], "hp": 1.0, "state": 0, "dead": false}
	# Act
	await _send([plain, boss])
	# Assert
	var a := world.call("entity", 30) as Node3D
	var b := world.call("entity", 31) as Node3D
	assert_str(str(b.get_meta("pvp_sent_by", ""))).is_equal("rouge")
	assert_bool(bool(b.get_meta("pvp_miniboss", false))).is_true()
	assert_bool(a.has_meta("pvp_sent_by")).is_false()
	assert_float(float(b.get("_visual_scale")) / float(a.get("_visual_scale"))).is_equal_approx(SCALE, 0.001)
	assert_object((b.get_node("HealthBar3D").call("colors") as Dictionary)["fill"]).is_equal(BarMirror.FILL)
	assert_object((a.get_node("HealthBar3D").call("colors") as Dictionary)["fill"]).is_equal(Color.GRAY)
	assert_array(catcher.errors).is_empty()
