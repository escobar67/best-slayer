extends GdUnitTestSuite
## Plan multijoueur E12 à E16 de bout en bout entre deux « machines » de ce processus (transport en mémoire) : l'hôte
## joue sur un serveur factice ; l'invité a sa vraie MatchServer et ses répliques. Les ennemis de l'hôte apparaissent
## chez l'invité (vraies scènes) au même endroit avec les mêmes PV et la même empreinte d'état ; une mort se joue sur la
## réplique, qui disparaît ensuite ; la gemme ramassée par le héros de l'invité disparaît et son XP vient de l'hôte ;
## l'offre de l'invité arrive chez lui, il la choisit, l'hôte reçoit le choix pour SON emplacement ; la vague et les
## éliminations suivent ; la fin de partie de l'hôte ouvre la fin chez l'invité sans changer de scène.
## Un seul processus : `Rng.authority_override = 0` (les répliques ne décident rien ; l'hôte factice ne tire aucun hasard).

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const XpGemScript := preload("res://src/gameplay/progression/xp_gem.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const Rng := preload("res://src/core/rng.gd")
const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")
const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const HazardScript := preload("res://src/gameplay/enemies/hazard.gd")
const EggScript := preload("res://src/gameplay/bosses/boss_egg.gd")
const MarkerScript := preload("res://src/gameplay/match/revive_marker.gd")
const BOSS_KIND := 5
const HostReplicatorScript := preload("res://src/net/host_replicator.gd")
const FxScript := preload("res://src/core/fx.gd")
const PETARD_KIND := 4
const VIOLET := Color(0.62, 0.2, 1.0, 0.45)
const MARK_AT := Vector3(3.0, 0.0, -2.0)

const POS_TOLERANCE := 0.05
const HP_TOLERANCE := 0.01
const GUEST_SLOT := 2
const OFFER_ID := 7
const GEM_VALUE := 3
## Cartes d'une offre de l'invité (seul l'identifiant compte ici).
const ITEMS: Array = [{"id": "carte_a"}, {"id": "carte_b"}, {"id": "carte_c"}]

var fx: RefCounted
var net: RefCounted
var catcher: CoopFixture.ErrorCatcher
var host: Node
var guest: Node
var server: Node
var host_root: Node3D
var host_wm: Node
var guest_root: Node3D
var guest_server: Node
var guest_wm: Node
var host_heroes: Array = []
var guest_heroes: Array = []
## Arène de l'invité d'une seconde partie (« Rejouer ensemble »), libérée après les sessions.
var second_root: Node3D


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	Rng.authority_override = 0


func after_test() -> void:
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	fx.call("cleanup")
	for n: Variant in [host_root, guest_root, second_root]:
		if is_instance_valid(n):
			(n as Node).free()
	NetSession.take_notice()


## Hôte (emplacement 1) et invité (2) en partie. L'hôte joue sur `server` dans `host_root` ; l'invité a sa MatchServer
## et son directeur de vagues dans `guest_root` (ses répliques y naissent).
func _start() -> bool:
	host = fx.call("machine", "Host", net, Fixture.config())
	assert_int(int(host.call("host", 0, "fantassin"))).is_equal(OK)
	guest = fx.call("machine", "Guest", net, Fixture.config())
	guest.set("hello_override", {"hero_id": "breche"})
	guest.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (host.call("lobby_players") as Array).size() == 2)
	host_root = Node3D.new()
	add_child(host_root)
	server = Fixture.FakeServer.new()
	host_root.add_child(server)
	host_wm = Fixture.FakeWaveManager.new()
	host_wm.name = "WaveManager"
	host_root.add_child(host_wm)
	guest_root = Node3D.new()
	add_child(guest_root)
	guest_server = MatchServerScript.new()
	guest_root.add_child(guest_server)
	guest_wm = Fixture.FakeWaveManager.new()
	guest_wm.name = "WaveManager"
	guest_wm.set("server", guest_server)
	guest_root.add_child(guest_wm)
	host_heroes = []
	guest_heroes = []
	for s in [1, GUEST_SLOT]:
		var hh := Fixture.FakeHero.new()
		hh.slot = s
		host_root.add_child(hh)
		host_heroes.append(hh)
		var gh := Fixture.FakeHero.new()
		gh.slot = s
		guest_root.add_child(gh)
		guest_heroes.append(gh)
	server.set("hero_list", host_heroes)
	assert_int(int(host.call("start_match", "tranche", "normal", 1234))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", guest_wm, guest_heroes, null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	host.call("attach_match", server)
	return await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.RUNNING)


func _world() -> RefCounted:
	return guest.get("_world")


func _ref(n: Node) -> int:
	return int((host.get("_replicator") as RefCounted).call("ref_of", n))


func _enemy(kind: int, pos: Vector3) -> Node3D:
	var e := Fixture.FakeEnemy.new(EventBatch.SCENES[kind])
	e.position = pos
	host_root.add_child(e)
	return e


func test_host_enemies_are_seen_by_the_guest_with_identical_fingerprints() -> void:
	# Arrange : un Faucheur, un Tireur, un Tank chez l'hôte
	assert_bool(await _start()).is_true()
	var foes: Array = []
	for i in 3:
		foes.append(_enemy(1 + i, Vector3(-4.0 + 4.0 * i, 0.0, 6.0)))
	await fx.call("wait_until", func() -> bool: return int(_world().call("replica_count")) == 3)
	# Act : 3 s chez l'hôte (les ennemis avancent et perdent des PV), puis 0,5 s d'arrêt
	for t in 180:
		for e: Node3D in foes:
			e.position += Vector3(0.0, 0.0, -0.03)
			e.set("health", float(e.get("health")) - 0.05)
		await get_tree().physics_frame
	for t in 30:
		await get_tree().physics_frame
	# Assert
	for e: Node3D in foes:
		var r := _world().call("entity", _ref(e)) as Node3D
		assert_object(r).is_not_null()
		assert_str(r.scene_file_path).is_equal(e.scene_file_path)
		assert_bool(guest_root.is_ancestor_of(r)).is_true()
		assert_float(r.global_position.distance_to(e.global_position)).is_less_equal(POS_TOLERANCE)
		assert_float(float(r.get("health"))).is_equal_approx(float(e.get("health")), HP_TOLERANCE)
	var counters: Dictionary = _world().get("counters")
	assert_int(int(counters["hash_ok"])).is_greater_equal(2)
	assert_int(int(counters["hash_diff"])).is_equal(0)
	assert_array(catcher.errors).is_empty()


func test_a_kill_on_the_host_plays_on_the_replica_which_then_goes() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var foe := _enemy(1, Vector3(2.0, 0.0, 4.0))
	await fx.call("wait_until", func() -> bool: return int(_world().call("replica_count")) == 1)
	var replica := _world().call("entity", _ref(foe)) as Node
	var died: Array = []
	replica.connect("died", func(_e: Node) -> void: died.append(true))
	# Act : tué par le héros de l'hôte, puis retiré
	foe.set("is_dead", true)
	Combat.events().killed.emit(foe, host_heroes[0])
	await fx.call("wait_until", func() -> bool: return not died.is_empty())
	var replica_id := replica.get_instance_id()
	foe.queue_free()
	await fx.call("wait_until", func() -> bool:
		return int(_world().call("replica_count")) == 0 and not is_instance_id_valid(replica_id))
	# Assert
	assert_array(died).is_equal([true])
	assert_bool(is_instance_id_valid(replica_id)).is_false()
	assert_array(catcher.errors).is_empty()


func test_guest_gem_goes_when_its_hero_picks_it_and_its_xp_comes_from_the_host() -> void:
	# Arrange : une gemme chez l'hôte
	assert_bool(await _start()).is_true()
	var gem := XpGemScript.new() as Node3D
	gem.set("value", GEM_VALUE)
	gem.position = Vector3(5.0, 0.5, 5.0)
	host_root.add_child(gem)
	await fx.call("wait_until", func() -> bool: return int(_world().call("replica_count")) == 1)
	var replica := _world().call("entity", _ref(gem)) as Node3D
	var mine: Array = []
	var others: Array = []
	guest_heroes[1].connect("xp_changed", func(x: int, n: int, l: int) -> void: mine.append([x, n, l]))
	guest_heroes[0].connect("xp_changed", func(x: int, n: int, l: int) -> void: others.append([x, n, l]))
	var seen := [replica != null and replica.get_script() == XpGemScript, int(replica.get("value")) if replica else 0]
	# Act : chez l'hôte, le héros de l'invité la ramasse (XP à SON emplacement, gemme retirée)
	gem.queue_free()
	host_heroes[1].call("add_xp", GEM_VALUE)
	await fx.call("wait_until", func() -> bool:
		return not mine.is_empty() and int((mine.back() as Array)[0]) == GEM_VALUE and int(_world().call("replica_count")) == 0)
	await fx.call("frames", 2)
	# Assert
	assert_array(seen).is_equal([true, GEM_VALUE])
	assert_bool(is_instance_valid(replica)).is_false()
	assert_array(mine.back()).is_equal([GEM_VALUE, Fixture.FakeHero.XP_NEEDED, 1])
	assert_array(others).is_empty()
	assert_array(catcher.errors).is_empty()


func test_guest_offer_is_chosen_there_and_applied_by_the_host_to_its_slot() -> void:
	# Arrange : une offre de niveau pour l'invité, une autre pour l'hôte
	assert_bool(await _start()).is_true()
	(server.get("offers_by_id") as Dictionary)[OFFER_ID] = {"id": OFFER_ID, "kind": "level", "level": 2, "items": ITEMS}
	(server.get("offers_by_id") as Dictionary)[OFFER_ID + 1] = {"id": OFFER_ID + 1, "kind": "level", "level": 2,
		"items": ITEMS}
	var reserved: Array = []
	guest_server.connect("offer_reserved", func(s: int, id: int) -> void: reserved.append([s, id]))
	# Act 1 : l'hôte réserve les deux offres
	server.emit_signal("offer_reserved", GUEST_SLOT, OFFER_ID)
	server.emit_signal("offer_reserved", 1, OFFER_ID + 1)
	await fx.call("wait_until", func() -> bool: return not reserved.is_empty())
	await fx.call("frames", 6)
	# Act 2 : l'invité prend la 2e carte, réessaie avant la réponse, puis vise l'offre de l'hôte
	var answers: Array = []
	guest_server.connect("offer_request_resolved", func(sl: int, id: int, kind: String, ok: bool, _r: String) -> void:
		answers.append([sl, id, kind, ok]))
	var first: Dictionary = guest_server.call("request_offer_choice", GUEST_SLOT, OFFER_ID, 1)
	var again: Dictionary = guest_server.call("request_offer_choice", GUEST_SLOT, OFFER_ID, 0)
	var other: Dictionary = guest_server.call("request_offer_choice", GUEST_SLOT, OFFER_ID + 1, 0)
	await fx.call("wait_until", func() -> bool: return not answers.is_empty())
	# Assert : seule l'offre de l'invité lui arrive ; un seul choix part, pour son emplacement vérifié par l'hôte ; il
	# n'est résolu chez l'invité qu'à la réponse
	assert_array(reserved).is_equal([[GUEST_SLOT, OFFER_ID]])
	assert_array((guest_server.call("offer_info", OFFER_ID) as Dictionary)["items"]).is_equal(ITEMS)
	assert_str(str(first["reason"])).is_equal("sent")
	assert_str(str(again["reason"])).is_equal("pending")
	assert_bool(bool(other["ok"])).is_false()
	assert_array(server.get("choices")).is_equal([[GUEST_SLOT, OFFER_ID, 1]])
	assert_array(answers).is_equal([[GUEST_SLOT, OFFER_ID, "choice", true]])
	assert_str(str((guest_server.get("offers") as RefCounted).call("refusal", GUEST_SLOT, OFFER_ID))).is_equal("already_resolved")
	assert_array(catcher.errors).is_empty()


func test_guest_follows_the_host_wave_and_kills() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var waves: Array = []
	guest_wm.connect("wave_started", func(w: int, t: int) -> void: waves.append([w, t]))
	# Act : vague 3 sur 8 et 12 éliminations chez l'hôte
	host_wm.set("current_wave", 3)
	server.set("kills", 12)
	await fx.call("wait_until", func() -> bool: return int(guest_server.get("kills")) == 12 and not waves.is_empty())
	# Assert
	assert_array(waves).is_equal([[3, 8]])
	assert_int(int(guest_wm.get("current_wave"))).is_equal(3)
	assert_int(int(guest_server.get("kills"))).is_equal(12)
	assert_int(int(guest_server.get("tick"))).is_greater(0)


func test_match_end_on_the_host_ends_the_match_on_the_guest_without_leaving_the_arena() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var ended: Array = []
	guest_server.connect("match_ended", func(o: int, r: String, why: String) -> void: ended.append([o, r, why]))
	# Act
	server.emit_signal("match_ended", MatchMath.Outcome.VICTORY, "won", "")
	await fx.call("wait_until", func() -> bool: return not ended.is_empty())
	await fx.call("frames", 6)
	# Assert : résultat de l'hôte ; l'écran de fin reste (aucune scène demandée après l'arène) ; la session revient au
	# salon au lieu de se fermer (« Rejouer ensemble », retour du test du 2026-11-22)
	assert_array(ended).is_equal([[MatchMath.Outcome.VICTORY, "won", ""]])
	assert_int(int(guest_server.get("outcome"))).is_equal(MatchMath.Outcome.VICTORY)
	assert_int(int(guest.get("state"))).is_equal(NetSession.State.LOBBY)
	assert_array(fx.get("loaded")["Guest"]).is_equal([NetSession.ARENA])
	assert_array(catcher.errors).is_empty()


## « Rejouer ensemble » (retour du premier test entre amis, 2026-11-22) : après une défaite, l'hôte et l'invité sont au
## même salon, connexion gardée, chacun avec le héros qu'il jouait, personne n'est prêt, le salon est rouvert.
func test_match_end_brings_host_and_guest_back_to_the_same_lobby() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	# Act
	server.emit_signal("match_ended", MatchMath.Outcome.DEFEAT, "lost", "team_wiped")
	var back: bool = await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (guest.get("lobby") as Dictionary).size() == 2)
	# Assert
	assert_bool(back).is_true()
	assert_int(int(host.get("state"))).is_equal(NetSession.State.HOSTING)
	assert_bool(bool(host.call("is_in_lobby"))).is_true()
	assert_bool(bool(guest.call("is_in_lobby"))).is_true()
	assert_dict(host.get("lobby")).is_equal({1: {"hero_id": "fantassin"}, GUEST_SLOT: {"hero_id": "breche"}})
	assert_dict(guest.get("lobby")).is_equal(host.get("lobby"))
	assert_bool(bool(host.call("all_guests_ready"))).is_false()
	assert_bool(bool((guest.call("my_choice") as Dictionary)["ready"])).is_false()
	assert_bool(bool((host.get("multiplayer") as SceneMultiplayer).refuse_new_connections)).is_false()
	assert_object(host.get("match_server")).is_null()
	assert_object(host.get("_replicator")).is_null()
	assert_object(guest.get("_world")).is_null()
	assert_bool(FileAccess.file_exists(str(guest.get("rejoin_ticket_path")))).is_false()
	assert_array(catcher.errors).is_empty()


## Seconde partie depuis le même salon : l'invité se remet prêt, l'hôte relance, les deux repartent en jeu ensemble.
func test_players_start_a_second_match_from_the_same_lobby() -> void:
	# Arrange : première partie gagnée, retour au salon ; l'invité change de héros et se met prêt
	assert_bool(await _start()).is_true()
	server.emit_signal("match_ended", MatchMath.Outcome.VICTORY, "won", "")
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOBBY)
	assert_bool(bool(guest.call("choose_hero", "severe"))).is_true()
	assert_bool(bool(guest.call("set_ready", true))).is_true()
	await fx.call("wait_until", func() -> bool: return bool(host.call("all_guests_ready")))
	# Act : l'hôte relance
	var err := int(host.call("start_match", "tranche", "difficile", 4321))
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	second_root = Node3D.new()
	var root2 := second_root
	add_child(root2)
	var server2: Node = MatchServerScript.new()
	root2.add_child(server2)
	var wm2: Node = Fixture.FakeWaveManager.new()
	wm2.name = "WaveManager"
	wm2.set("server", server2)
	root2.add_child(wm2)
	var heroes2: Array = []
	for slot in [1, GUEST_SLOT]:
		var h := Fixture.FakeHero.new()
		h.slot = slot
		root2.add_child(h)
		heroes2.append(h)
	guest.call("attach_arena", wm2, heroes2, null)
	await fx.call("wait_until", func() -> bool:
		return (fx.get("loaded")["Host"] as Array).count(NetSession.ARENA) == 2)
	host.call("attach_match", server)
	var running: bool = await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.RUNNING)
	# Les commandes de l'invité arrivent au serveur de l'hôte dans la seconde partie (tampon d'entrées neuf : les ticks de
	# l'invité repartent de 0 ; un tampon gardé de la première partie les prendrait pour d'anciennes trames)
	var inputs: Dictionary = server.get("inputs")
	var before := (inputs.get(GUEST_SLOT, []) as Array).size()
	for t in 12:
		guest.call("_on_local_frame", Fixture.frame(t, Vector2(0, 1)))
		await get_tree().physics_frame
	await fx.call("frames", 10)
	var fed := (inputs.get(GUEST_SLOT, []) as Array).size() - before
	# Assert : même connexion, nouvelle partie avec le nouveau héros de l'invité et les réglages de l'hôte
	assert_int(err).is_equal(OK)
	assert_bool(running).is_true()
	assert_int(fed).is_greater_equal(10)
	assert_int(int(host.get("state"))).is_equal(NetSession.State.RUNNING)
	assert_int(int((guest.get("setup") as Dictionary)["seed"])).is_equal(4321)
	assert_str(str((guest.get("setup") as Dictionary)["difficulty"])).is_equal("difficile")
	assert_array(fx.get("loaded")["Guest"]).is_equal([NetSession.ARENA, NetSession.ARENA])
	var players: Array = (host.get("setup") as Dictionary)["players"]
	assert_str(str((players.filter(func(p: Dictionary) -> bool: return int(p["slot"]) == GUEST_SLOT)[0] as Dictionary)["hero_id"])) \
		.is_equal("severe")
	assert_array(catcher.errors).is_empty()


## Après la partie, l'hôte qui quitte le salon (hub) ferme la session : l'invité est prévenu et quitte aussi.
func test_leaving_the_kept_lobby_for_the_hub_closes_the_session_for_everyone() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	server.emit_signal("match_ended", MatchMath.Outcome.VICTORY, "won", "")
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOBBY)
	# Act : changement de scène vers une scène qui n'est ni l'accueil ni l'arène (le hub)
	host.call("_on_scene_changed")
	var closed: bool = await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.OFFLINE)
	# Assert
	assert_bool(closed).is_true()
	assert_int(int(host.get("state"))).is_equal(NetSession.State.OFFLINE)
	assert_str(str(NetSession.notice.get("code", ""))).is_equal("host_left")


## Décor du monde chez l'invité (entités qui ne sont pas des ennemis), par genre.
func _guest_kind(kind: String) -> Array:
	var out: Array = []
	var entities: Dictionary = _world().get("_entities")
	for id: int in entities:
		if entities[id]["kind"] == kind and is_instance_valid(entities[id]["node"]):
			out.append(entities[id]["node"])
	return out


func test_boss_marks_hazards_eggs_and_props_appear_on_the_guest_and_follow_the_host() -> void:
	# Arrange : un boss chez l'hôte (dans le directeur de vagues, comme le vrai)
	assert_bool(await _start()).is_true()
	var boss := Fixture.FakeBoss.new(EventBatch.SCENES[BOSS_KIND])
	host_wm.add_child(boss)
	await fx.call("wait_until", func() -> bool: return int(_world().call("replica_count")) == 1)
	var made := {}
	boss.act = func(b: Node3D) -> void:   # pendant SA physique : marque, flaque, œuf, orbe
		var parent := b.get_parent()
		made["mark"] = BossZones.mark_sector(parent, MARK_AT, 0.0, TAU, 2.0, 4.0, VIOLET)
		var pool := HazardScript.new() as Node3D
		pool.set("radius", 2.5)
		pool.set("duration", 30.0)
		pool.set("color", Color(0.45, 1.0, 0.35))
		parent.add_child(pool)
		pool.global_position = Vector3(-4.0, 0.05, 1.0)
		made["pool"] = pool
		var egg := EggScript.new() as Node3D
		var ball := SphereMesh.new()
		ball.radius = 0.6
		ball.height = 1.3
		egg.call("setup", {"hatch_time": 30.0}, BossZones.primitive(ball, Color(0.55, 0.32, 0.2)))
		parent.add_child(egg)
		egg.global_position = Vector3(1.0, 0.0, 5.0)
		made["egg"] = egg
		var orb := BossZones.primitive(ball.duplicate() as Mesh, Color(0.73, 0.39, 1.0), 2.5)
		parent.add_child(orb)
		orb.global_position = Vector3(0.0, 1.0, 0.0)
		made["orb"] = orb
	# … et un visuel posé hors du tour du boss (effet local d'un héros) : jamais envoyé
	var local_fx := MeshInstance3D.new()
	local_fx.mesh = BoxMesh.new()
	host_wm.add_child(local_fx)
	await fx.call("wait_until", func() -> bool: return _guest_kind("deco").size() == 2 and _guest_kind("egg").size() == 1)
	await fx.call("frames", 4)
	var guest_mark: Node3D = null
	var guest_orb: Node3D = null
	for d: Node3D in _guest_kind("deco"):
		if (d as MeshInstance3D).mesh is ArrayMesh:
			guest_mark = d
		else:
			guest_orb = d
	# Act : l'orbe file, la jauge de la marque avance puis la marque s'éteint
	(made["orb"] as Node3D).global_position = Vector3(6.0, 1.0, -3.0)
	BossZones.set_progress(made["mark"], 0.8)
	(made["mark"] as Node3D).visible = false
	for i in 12:
		await get_tree().physics_frame
	var orb_after := guest_orb.global_position
	var mark_after := [guest_mark.visible, TelegraphDecal.progress_of((guest_mark as MeshInstance3D).material_override)]
	for k: String in made:
		(made[k] as Node).queue_free()
	await fx.call("wait_until", func() -> bool:
		return _guest_kind("deco").is_empty() and _guest_kind("hazard").is_empty() and _guest_kind("egg").is_empty())
	# Assert
	# Télégraphe au sol (audit visuel du 2026-12-03) : même matière que chez l'hôte, même couleur, jauge transmise
	var mat := (guest_mark as MeshInstance3D).material_override
	assert_bool(TelegraphDecal.is_decal(mat)).is_true()
	assert_bool(TelegraphDecal.color_of(mat).is_equal_approx(VIOLET)).is_true()
	assert_float(guest_mark.global_position.distance_to(Vector3(MARK_AT.x, BossZones.MARK_HEIGHT, MARK_AT.z))) \
		.is_less_equal(POS_TOLERANCE)
	assert_float(orb_after.distance_to(Vector3(6.0, 1.0, -3.0))).is_less_equal(POS_TOLERANCE)
	assert_bool(mark_after[0]).is_false()
	assert_float(float(mark_after[1])).is_equal_approx(0.8, 1.0 / 255.0 + 0.001)
	assert_bool(_guest_kind("deco").is_empty()).is_true()
	assert_int(int((host.get("_replicator") as RefCounted).call("ref_of", local_fx))).is_equal(0)
	local_fx.queue_free()
	assert_array(catcher.errors).is_empty()


func test_boss_hazard_and_egg_keep_their_shape_and_do_not_collide_on_the_guest() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var boss := Fixture.FakeBoss.new(EventBatch.SCENES[BOSS_KIND])
	host_wm.add_child(boss)
	var made := {}
	boss.act = func(b: Node3D) -> void:
		var pool := HazardScript.new() as Node3D
		pool.set("radius", 2.5)
		pool.set("warn_time", 1.0)
		pool.set("duration", 30.0)
		pool.set("color", Color(0.45, 1.0, 0.35))
		b.get_parent().add_child(pool)
		pool.global_position = Vector3(-4.0, 0.05, 1.0)
		made["pool"] = pool
		var egg := EggScript.new() as Node3D
		egg.call("setup", {"size": 1.4}, BossZones.primitive(BoxMesh.new(), Color(0.36, 0.3, 0.26)))
		b.get_parent().add_child(egg)
		egg.global_position = Vector3(2.0, 0.0, 2.0)
		made["egg"] = egg
	# Act
	await fx.call("wait_until", func() -> bool: return _guest_kind("hazard").size() == 1 and _guest_kind("egg").size() == 1)
	var pool: Node3D = _guest_kind("hazard")[0]
	var egg: Node3D = _guest_kind("egg")[0]
	# Assert
	assert_float(float(pool.get("radius"))).is_equal(2.5)
	assert_float(float(pool.get("warn_time"))).is_equal(1.0)
	assert_float(pool.global_position.distance_to(Vector3(-4.0, 0.05, 1.0))).is_less_equal(POS_TOLERANCE)
	assert_float(float(egg.get("box_size"))).is_equal(1.4)
	assert_int((egg as CollisionObject3D).collision_layer).is_equal(0)
	for k: String in made:
		(made[k] as Node).queue_free()
	assert_array(catcher.errors).is_empty()


func test_revive_stele_and_downed_allies_reach_the_guest() -> void:
	# Arrange : le héros de l'hôte est à terre, sa stèle se remplit
	assert_bool(await _start()).is_true()
	var stele := MarkerScript.new() as Node3D
	stele.call("setup", Color("#ff8ad8"), 2.5)
	host_root.add_child(stele)
	stele.global_position = Vector3(4.0, 0.0, 4.0)
	server.set("downs", [{"slot": 1, "seconds_left": 8.0, "revive": 0.25, "pos": Vector3(4.0, 0.0, 4.0)}])
	await fx.call("wait_until", func() -> bool: return _guest_kind("marker").size() == 1)
	# Act : un allié se tient dans le cercle
	stele.call("set_progress", 0.5, true)
	await fx.call("wait_until", func() -> bool: return float(_guest_kind("marker")[0].get("progress")) >= 0.49)
	var downs: Array = guest_server.call("downed")
	# Assert
	var shown: Node3D = _guest_kind("marker")[0]
	assert_float(float(shown.get("progress"))).is_equal_approx(0.5, 0.02)
	assert_bool(shown.get("color").is_equal_approx(Color("#ff8ad8"))).is_true()
	assert_float(shown.global_position.distance_to(Vector3(4.0, 0.0, 4.0))).is_less_equal(POS_TOLERANCE)
	assert_int(downs.size()).is_equal(1)
	assert_int(int(downs[0]["slot"])).is_equal(1)
	assert_float(float(downs[0]["revive"])).is_equal_approx(0.25, 0.001)
	assert_float(float(downs[0]["seconds_left"])).is_less_equal(8.0)
	stele.queue_free()
	assert_array(catcher.errors).is_empty()


func test_allies_level_and_pending_offers_reach_the_guest() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var team := {1: {"level": 4, "offers": 0}, GUEST_SLOT: {"level": 2, "offers": 3}}
	# Act : portraits des alliés (E22) : niveau et offres en attente vus par l'hôte
	server.set("team", team)
	var seen: bool = await fx.call("wait_until", func() -> bool:
		return not (guest_server.call("team_info") as Dictionary).is_empty())
	# Assert
	assert_bool(seen).is_true()
	assert_dict(guest_server.call("team_info")).is_equal(team)
	# Puis l'allié choisit une offre : la liste suit
	server.set("team", {1: {"level": 4, "offers": 0}, GUEST_SLOT: {"level": 3, "offers": 2}})
	var followed: bool = await fx.call("wait_until", func() -> bool:
		return int((guest_server.call("team_info") as Dictionary)[GUEST_SLOT]["offers"]) == 2)
	assert_bool(followed).is_true()
	assert_array(catcher.errors).is_empty()


func test_guest_notes_its_meta_gains_at_each_wave_end() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var prof: RefCounted = guest.get("profile_sink")
	assert_bool(bool(prof.call("multi_active"))).is_true()
	# Act : l'hôte envoie à l'invité ses mesures figées au début de la vague 4
	server.set("slot_state", {GUEST_SLOT: {"run": {"wave": 4, "kills": 33, "hero": "breche", "level": 5}}})
	var noted: bool = await fx.call("wait_until", func() -> bool: return not (prof.get("notes") as Array).is_empty())
	await fx.call("frames", 40)   # le même état renvoyé n'est pas renoté
	# Assert
	assert_bool(noted).is_true()
	assert_int((prof.get("notes") as Array).size()).is_equal(1)
	assert_int(int((prof.get("notes") as Array)[0]["kills"])).is_equal(33)
	assert_array(catcher.errors).is_empty()


func test_host_who_leaves_ends_the_guest_match_with_its_gains_and_a_summary() -> void:
	# Arrange : l'invité a noté sa vague 4
	assert_bool(await _start()).is_true()
	var prof: RefCounted = guest.get("profile_sink")
	server.set("slot_state", {GUEST_SLOT: {"run": {"wave": 4, "kills": 33, "hero": "breche", "level": 5}}})
	await fx.call("wait_until", func() -> bool: return not (prof.get("notes") as Array).is_empty())
	# Act : l'hôte quitte (départ, plantage : même fin chez l'invité)
	host.call("leave")
	var back: bool = await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.OFFLINE)
	# Assert : défaite (gains gardés), pas un abandon ; message avec le bilan ; retour au menu
	assert_bool(back).is_true()
	var records: Array = prof.get("records")
	assert_int(records.size()).is_equal(1)
	assert_str(str(records[0][0])).is_equal("lost")
	assert_int(int((records[0][1] as Dictionary)["kills"])).is_equal(33)
	assert_dict(NetSession.notice).is_equal({"code": "host_left", "args": [4, 33, 7]})
	assert_array(fx.get("loaded")["Guest"]).contains([NetSession.MENU])


func test_host_abandon_is_a_defeat_with_gains_for_the_guest() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var prof: RefCounted = guest.get("profile_sink")
	server.set("run", {"wave": 7, "kills": 51, "hero": "breche"})
	# Act : l'hôte abandonne : fin de partie « abandoned » envoyée à l'invité avec ses mesures finales
	server.emit_signal("match_ended", 2, "abandoned", "abandoned")
	var done: bool = await fx.call("wait_until", func() -> bool: return not (prof.get("records") as Array).is_empty())
	# Assert : un abandon ferme la session (pas de retour au salon)
	assert_bool(done).is_true()
	assert_bool(await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.OFFLINE)) \
		.is_true()
	assert_int(int(host.get("state"))).is_equal(NetSession.State.OFFLINE)
	var rec: Array = (prof.get("records") as Array)[0]
	assert_str(str(rec[0])).is_equal("lost")
	assert_int(int((rec[1] as Dictionary)["kills"])).is_equal(51)


func test_guest_who_leaves_on_purpose_gains_nothing() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var prof: RefCounted = guest.get("profile_sink")
	# Act
	guest.call("leave")
	# Assert
	assert_str(str((prof.get("records") as Array)[0][0])).is_equal("abandoned")


func test_guest_sees_its_rerolls_wallet_and_forge_and_its_requests_reach_the_host() -> void:
	# Arrange : l'hôte tient l'état du joueur 2
	assert_bool(await _start()).is_true()
	(server.get("slot_state") as Dictionary)[GUEST_SLOT] = {"rerolls": 1, "economy": true,
		"wallet": {"amounts": {"gold": 42, "ferrite": 3}}, "forge": {"ok": true, "state": {"rank": 2}, "offer": {},
		"cost": {"gold": 10, "ferrite": 1}, "refusals": {"track:lame": "", "track:garde": "Rang maximal"}}}
	var wallet_seen: Array = []
	guest_server.connect("wallet_changed", func(slot: int) -> void: wallet_seen.append(slot))
	await fx.call("wait_until", func() -> bool: return int(guest_server.call("rerolls_left", GUEST_SLOT)) == 1)
	# Act : achat refusé localement (motif de l'hôte), achat permis (envoyé à l'hôte)
	var refused: String = guest_server.call("buy_at_forge", "track:garde", GUEST_SLOT)
	var sent: String = guest_server.call("buy_at_forge", "track:lame", GUEST_SLOT)
	await fx.call("wait_until", func() -> bool: return not (server.get("forge_buys") as Array).is_empty())
	# Assert
	assert_int(int((guest_server.call("wallet", GUEST_SLOT) as RefCounted).call("amount", "gold"))).is_equal(42)
	assert_array(wallet_seen).contains([GUEST_SLOT])
	assert_bool(bool(guest_server.call("can_use_forge", GUEST_SLOT))).is_true()
	assert_dict(guest_server.call("forge_cost", GUEST_SLOT)).is_equal({"gold": 10, "ferrite": 1})
	assert_str(refused).is_equal("Rang maximal")
	assert_str(sent).is_empty()
	assert_array(server.get("forge_buys")).is_equal([[GUEST_SLOT, "track:lame"]])
	assert_array(catcher.errors).is_empty()


## Débit (mesure du 2026-12-06) : quand seul le portefeuille change, l'hôte n'envoie que le portefeuille ; la forge
## (≈ 2 ko avec ses refus) ne repart pas et l'écran de forge de l'invité n'est pas redessiné.
func test_wallet_change_alone_does_not_resend_the_forge() -> void:
	# Arrange : état complet reçu par l'invité
	assert_bool(await _start()).is_true()
	var st := {"rerolls": 1, "economy": true, "wallet": {"amounts": {"gold": 42}}, "forge": {"ok": true,
		"state": {"rank": 2}, "offer": {}, "cost": {"gold": 10}, "refusals": {"track:lame": ""}}}
	(server.get("slot_state") as Dictionary)[GUEST_SLOT] = st
	await fx.call("wait_until", func() -> bool:
		return int((guest_server.call("wallet", GUEST_SLOT) as RefCounted).call("amount", "gold")) == 42)
	var forge_seen: Array = []
	guest_server.connect("forge_changed", func() -> void: forge_seen.append(true))
	# Act : une pièce ramassée
	var next := st.duplicate(true)
	next["wallet"] = {"amounts": {"gold": 43}}
	(server.get("slot_state") as Dictionary)[GUEST_SLOT] = next
	var got: bool = await fx.call("wait_until", func() -> bool:
		return int((guest_server.call("wallet", GUEST_SLOT) as RefCounted).call("amount", "gold")) == 43)
	await fx.call("frames", 40)
	# Assert : portefeuille à jour, forge gardée sans renvoi
	assert_bool(got).is_true()
	assert_array(forge_seen).is_empty()
	assert_bool(bool(guest_server.call("can_use_forge", GUEST_SLOT))).is_true()
	assert_array(catcher.errors).is_empty()


## Pause à plusieurs (protocole 4) : la forge et l'offre ouvertes chez l'invité sont dites à l'hôte, qui l'attend.
func test_guest_forge_and_offer_screens_are_reported_to_the_host() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	# Act : l'invité ouvre sa forge et son offre, puis les ferme
	guest_server.call("set_forge_open", GUEST_SLOT, true)
	guest_server.call("set_offer_open", GUEST_SLOT, true)
	guest_server.call("set_forge_open", GUEST_SLOT, false)
	guest_server.call("set_offer_open", GUEST_SLOT, false)
	await fx.call("wait_until", func() -> bool: return (server.get("shown") as Array).size() == 4)
	# Assert : pour SON emplacement, dans l'ordre
	assert_array(server.get("shown")).is_equal([["forge", GUEST_SLOT, true], ["offer", GUEST_SLOT, true],
		["forge", GUEST_SLOT, false], ["offer", GUEST_SLOT, false]])
	assert_array(catcher.errors).is_empty()


## Pause à plusieurs : l'invité voit le compte à rebours de l'hôte, les joueurs attendus et son horloge de rythme.
func test_guest_follows_the_host_break_countdown_and_pace_clock() -> void:
	# Arrange : pause de l'hôte, 9 s restantes, joueur 2 attendu ; 2 s de surplus déjà
	assert_bool(await _start()).is_true()
	server.set("tick", 6000)   # 100 s de partie : l'horloge de rythme reste positive
	server.set("phase", 2)
	host_wm.set("pause", [9, 1 << GUEST_SLOT])
	server.set("break_bonus_ticks", 120)
	# Act
	await fx.call("wait_until", func() -> bool: return guest_wm.get("mirror_break") == [9, 1 << GUEST_SLOT])
	# Assert
	assert_array(guest_wm.get("mirror_break")).is_equal([9, 1 << GUEST_SLOT])
	assert_int(int(guest_server.get("break_bonus_ticks"))).is_equal(120)
	assert_float(float(guest_server.call("pace_clock"))).is_equal_approx(float(guest_server.call("clock")) - 2.0, 0.001)
	assert_array(catcher.errors).is_empty()


func test_guest_reroll_is_done_by_the_host_and_brings_new_cards() -> void:
	# Arrange : une offre de l'invité, une relance restante
	assert_bool(await _start()).is_true()
	(server.get("offers_by_id") as Dictionary)[OFFER_ID] = {"id": OFFER_ID, "kind": "level", "level": 2,
		"items": ITEMS.duplicate(true)}
	(server.get("slot_state") as Dictionary)[GUEST_SLOT] = {"rerolls": 1}
	server.emit_signal("offer_reserved", GUEST_SLOT, OFFER_ID)
	await fx.call("wait_until", func() -> bool:
		return bool((guest_server.get("offers") as RefCounted).call("has_offer", OFFER_ID)) \
			and int(guest_server.call("rerolls_left", GUEST_SLOT)) == 1)
	# Act
	var answer: Dictionary = guest_server.call("request_reroll", GUEST_SLOT, OFFER_ID)
	await fx.call("wait_until", func() -> bool:
		return (guest_server.call("offer_info", OFFER_ID)["items"] as Array).back() == {"id": "carte_relancee"})
	# Assert
	assert_str(str(answer["reason"])).is_equal("sent")
	assert_array(server.get("rerolls_asked")).is_equal([[GUEST_SLOT, OFFER_ID]])
	assert_dict((guest_server.call("offer_info", OFFER_ID)["items"] as Array).back()).is_equal({"id": "carte_relancee"})
	assert_array(catcher.errors).is_empty()


func test_online_host_runs_bosses_after_the_rest_of_the_tick() -> void:
	# Arrange (ADR-0015, précisions du 2026-11-22) : ordre des physiques d'un tick chez l'hôte en ligne
	assert_bool(await _start()).is_true()
	var order: Array = []
	var boss := Fixture.FakeBoss.new(EventBatch.SCENES[BOSS_KIND])
	host_wm.add_child(boss)
	var hero: Node3D = host_heroes[0]
	hero.set_physics_process(true)
	# Act : un tick où le héros (priorité 0) et le boss agissent
	await get_tree().physics_frame
	boss.act = func(_b: Node3D) -> void: order.append("boss")
	var probe := Fixture.TickProbe.new()
	probe.on_tick = func() -> void: order.append("hero")
	host_root.add_child(probe)
	await get_tree().physics_frame
	await get_tree().physics_frame
	probe.queue_free()
	# Assert
	assert_int(boss.process_physics_priority).is_equal(HostReplicatorScript.BOSS_PRIORITY)
	assert_array(order.slice(0, 2)).is_equal(["hero", "boss"])
	assert_array(catcher.errors).is_empty()


## Anneaux d'effet visibles chez l'invité (nœuds de Fx.ring sous son arène).
func _guest_rings() -> Array:
	return guest_root.find_children("*", "MeshInstance3D", true, false).filter(func(n: Node) -> bool:
		return n.is_in_group(&"fx") and n.has_meta(&"fx_ring"))


func test_a_petard_whose_fuse_runs_out_explodes_on_the_guest_too() -> void:
	# Arrange : un Pétard chez l'hôte, mèche allumée
	assert_bool(await _start()).is_true()
	var foe := _enemy(PETARD_KIND, Vector3(3.0, 0.0, 3.0))
	await fx.call("wait_until", func() -> bool: return int(_world().call("replica_count")) == 1)
	var replica := _world().call("entity", _ref(foe)) as Node
	var died: Array = []
	replica.connect("died", func(_e: Node) -> void: died.append(true))
	var rings_before := _guest_rings().size()
	# Act : la mèche arrive au bout (mort SANS coup mortel : aucun Combat.events().killed)
	foe.set("_fuse_lit", true)
	foe.set("is_dead", true)
	foe.emit_signal("died", foe)
	await fx.call("wait_until", func() -> bool: return not died.is_empty())
	# Assert : il explose chez l'invité (anneau de l'explosion joué ici), puis meurt
	assert_array(died).is_equal([true])
	assert_int(_guest_rings().size()).is_greater(rings_before)
	foe.queue_free()
	assert_array(catcher.errors).is_empty()


func test_an_enemy_dead_before_its_announce_is_never_shown() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var used := int((host.get("_replicator").get("ids") as RefCounted).call("in_use"))
	# Act : tué dans le tick même de son apparition
	var foe := _enemy(1, Vector3(1.0, 0.0, 1.0))
	foe.set("is_dead", true)
	await fx.call("frames", 20)
	var shown := int(_world().call("replica_count"))
	foe.queue_free()
	await fx.call("frames", 10)
	# Assert
	assert_int(shown).is_equal(0)
	assert_int(int((host.get("_replicator").get("ids") as RefCounted).call("in_use"))).is_equal(used)
	assert_array(catcher.errors).is_empty()


func test_a_player_who_leaves_disappears_for_the_others() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var gone_id := (guest_heroes[0] as Node).get_instance_id()
	# Act : le joueur 1 quitte la partie chez l'hôte (son héros n'est plus dans la partie)
	server.set("hero_list", [host_heroes[1]])
	await fx.call("wait_until", func() -> bool: return not is_instance_id_valid(gone_id))
	# Assert
	assert_bool(is_instance_id_valid(gone_id)).is_false()
	assert_object(_world().call("hero", 1)).is_null()
	assert_object(_world().call("hero", GUEST_SLOT)).is_not_null()
	assert_array(catcher.errors).is_empty()


func test_boss_rings_are_replayed_and_local_effects_are_never_sent() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var boss := Fixture.FakeBoss.new(EventBatch.SCENES[BOSS_KIND])
	host_wm.add_child(boss)
	await fx.call("wait_until", func() -> bool: return int(_world().call("replica_count")) == 1)
	await fx.call("frames", 6)
	var used := int((host.get("_replicator").get("ids") as RefCounted).call("in_use"))
	var rings_before := _guest_rings().size()
	# Act : le boss frappe le sol (anneau + éclat d'impact) ; un effet local d'un héros hors du tour du boss
	boss.act = func(b: Node3D) -> void:
		FxScript.ring(b.get_parent(), Vector3(5.0, 0.0, -5.0), 4.0, Color(1.0, 0.3, 0.15, 0.9))
		FxScript.impact(b.get_parent(), Vector3(5.0, 0.0, -5.0), 2.0, Color.ORANGE)
	FxScript.ring(host_wm, Vector3(-6.0, 0.0, 6.0), 2.0, Color.WHITE)
	await fx.call("wait_until", func() -> bool: return _guest_rings().size() > rings_before)
	await fx.call("frames", 6)
	# Assert : un seul anneau rejoué chez l'invité, au bon endroit ; aucun décor, aucun identifiant pris
	var rings := _guest_rings()
	assert_int(rings.size() - rings_before).is_equal(1)
	var r: Array = (rings.back() as Node).get_meta(&"fx_ring")
	assert_vector(r[0]).is_equal(Vector3(5.0, 0.0, -5.0))
	assert_float(float(r[1])).is_equal(4.0)
	assert_bool(_guest_kind("deco").is_empty()).is_true()
	assert_int(int((host.get("_replicator").get("ids") as RefCounted).call("in_use"))).is_equal(used)
	assert_array(catcher.errors).is_empty()
