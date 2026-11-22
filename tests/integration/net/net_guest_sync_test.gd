extends GdUnitTestSuite
## Invité réseau (plan multijoueur, 2026-11-22), entre deux « machines » de ce processus (transport en mémoire) :
## - les mutateurs tirés par l'hôte arrivent chez l'invité avec « go » (bandeau, Nuit Néon, fiche du héros) ;
## - un invité Fantassin voit SES marques de Rouille sur les ennemis (et seulement les siennes) ;
## - un invité dont le jeu a planté le relance, rejoint la même adresse avec son billet de retour et reprend sa place :
##   arène rechargée, objets et niveau de son héros repris, monde de l'hôte, ses entrées de nouveau jouées ; même quand
##   l'hôte n'a pas encore vu la coupure ;
## - sa progression de méta reprend la MÊME partie (comptée une seule fois).

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const MutatorSet := preload("res://src/gameplay/mutators/mutator_set.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const RejoinTicket := preload("res://src/net/rejoin_ticket.gd")
const RustMarks := preload("res://src/gameplay/player/rust_marks.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")

const GUEST_SLOT := 2
const TICKET := "user://test_net_guest_sync/rejoin.json"

var fx: RefCounted
var net: RefCounted
var catcher: CoopFixture.ErrorCatcher
var host: Node
var guest: Node
var server: Node
var host_root: Node3D
var guest_root: Node3D
var guest_server: Node
var host_heroes: Array = []
var guest_heroes: Array = []


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	Rng.authority_override = 0
	RejoinTicket.clear(TICKET)


func after_test() -> void:
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	fx.call("cleanup")
	for n: Variant in [host_root, guest_root]:
		if is_instance_valid(n):
			(n as Node).free()
	for n in get_tree().root.get_children():
		if n.name == "ReconnectOverlay":
			n.free()
	NetSession.take_notice()
	RejoinTicket.clear(TICKET)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(TICKET.get_base_dir()))


## Arène factice d'un invité : racine, vrai MatchServer, directeur de vagues, héros des emplacements 1 et 2.
func _guest_arena() -> Array:
	var root := Node3D.new()
	add_child(root)
	var gs := MatchServerScript.new()
	root.add_child(gs)
	var wm := Fixture.FakeWaveManager.new()
	wm.name = "WaveManager"
	wm.set("server", gs)
	root.add_child(wm)
	var heroes: Array = []
	for s in [1, GUEST_SLOT]:
		var gh := Fixture.FakeHero.new()
		gh.slot = s
		root.add_child(gh)
		heroes.append(gh)
	return [root, gs, wm, heroes]


## Hôte (emplacement 1, mutateurs `mutator_ids`) et invité (2) en partie.
func _start(mutator_ids: Array = [], host_cfg := {}, guest_cfg := {}) -> bool:
	host = fx.call("machine", "Host", net, Fixture.config(host_cfg))
	assert_int(int(host.call("host", 0, "fantassin"))).is_equal(OK)
	guest = fx.call("machine", "Guest", net, Fixture.config(guest_cfg))
	guest.set("hello_override", {"hero_id": "fantassin"})
	guest.set("rejoin_ticket_path", TICKET)
	guest.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (host.call("lobby_players") as Array).size() == 2)
	host_root = Node3D.new()
	add_child(host_root)
	server = Fixture.FakeServer.new()
	server.set("mutators", MutatorSet.new(GameData.get_domain("mutators"), mutator_ids))
	host_root.add_child(server)
	var host_wm := Fixture.FakeWaveManager.new()
	host_wm.name = "WaveManager"
	host_root.add_child(host_wm)
	host_heroes = []
	for s in [1, GUEST_SLOT]:
		var hh := Fixture.FakeHero.new()
		hh.slot = s
		host_root.add_child(hh)
		host_heroes.append(hh)
	server.set("hero_list", host_heroes)
	var arena := _guest_arena()
	guest_root = arena[0]
	guest_server = arena[1]
	guest_heroes = arena[3]
	assert_int(int(host.call("start_match", "tranche", "normal", 1234))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", arena[2], guest_heroes, guest_heroes[1])
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	host.call("attach_match", server)
	return await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.RUNNING)


func _enemy(kind: int, pos: Vector3) -> Node3D:
	var e := Fixture.FakeEnemy.new(EventBatch.SCENES[kind])
	e.position = pos
	e.add_to_group(&"enemy")
	host_root.add_child(e)
	return e


func _ref(n: Node) -> int:
	return int((host.get("_replicator") as RefCounted).call("ref_of", n))


func _entity(session: Node, n: Node) -> Node:
	var world: Variant = session.get("_world")
	return (world as RefCounted).call("entity", _ref(n)) if world != null else null


# --- Mutateurs ---------------------------------------------------------------------------------------

func test_guest_receives_the_mutators_drawn_by_the_host() -> void:
	# Arrange + Act : partie lancée avec la Nuit Néon chez l'hôte
	assert_bool(await _start(["nuit_neon"])).is_true()
	# Assert : le MatchServer de l'invité porte le même mutateur (bandeau, ambiance, fiche)
	var ids: Array = Array((guest_server.get("mutators") as RefCounted).get("ids"))
	assert_array(ids).is_equal(["nuit_neon"])
	assert_float(float(guest_server.call("mutator_hook", "neon_night", 0.0))).is_greater(0.0)
	assert_array(catcher.errors).is_empty()


# --- Marques de Rouille ------------------------------------------------------------------------------

func test_fantassin_guest_sees_its_own_rust_marks_and_not_the_host_ones() -> void:
	# Arrange : un ennemi vu des deux côtés
	assert_bool(await _start()).is_true()
	var foe := _enemy(1, Vector3(-3.0, 0.0, 5.0))
	await fx.call("wait_until", func() -> bool: return _entity(guest, foe) != null)
	# Act : le Fantassin de l'invité (J2) pose 2 marques, celui de l'hôte (J1) 3
	var mine: Label3D = RustMarks.attach(foe, RustMarks.node_name_for(GUEST_SLOT), GUEST_SLOT, false, 4.0)
	mine.call("add_mark", 3, 3)
	mine.call("add_mark", 3, 3)
	var hosts: Label3D = RustMarks.attach(foe, RustMarks.node_name_for(1), 1, true, 4.0)
	for i in 3:
		hosts.call("add_mark", 3, 3)
	var replica := _entity(guest, foe)
	var shown: bool = await fx.call("wait_until", func() -> bool:
		var l := replica.get_node_or_null("RustMarks")
		return l != null and int(l.get("count")) == 2)
	# Assert : ses 2 marques, affichées ; puis elles tombent chez l'hôte → cachées chez lui
	assert_bool(shown).is_true()
	var label := replica.get_node("RustMarks") as Label3D
	assert_bool(label.visible).is_true()
	mine.call("take_all")
	var gone: bool = await fx.call("wait_until", func() -> bool: return not label.visible)
	assert_bool(gone).is_true()
	assert_array(catcher.errors).is_empty()


# --- Retour après un redémarrage du jeu ---------------------------------------------------------------

## L'invité « plante » : sa session disparaît sans prévenir l'hôte et sans effacer son billet. `cut` : la liaison est
## coupée (l'hôte le voit) ; sinon elle reste ouverte chez l'hôte (jeu tué puis relancé avant le délai de coupure).
func _crash_guest(cut: bool) -> void:
	var peer: Variant = guest.get("_peer")
	var branch := guest.get_parent()
	guest.set("rejoin_ticket_path", "user://test_net_guest_sync/none.json")   # un plantage n'efface rien
	if cut and peer is MultiplayerPeer:
		(peer as MultiplayerPeer).close()
	guest.set("_peer", null)
	branch.remove_child(guest)
	guest.free()
	# Plus personne ne lit la liaison de ce poste ; chez l'hôte, elle reste ouverte tant qu'elle n'est pas fermée
	get_tree().set_multiplayer(null, branch.get_path())
	if is_instance_valid(guest_root):
		guest_root.free()


## Le jeu relancé rejoint la même adresse (nouvelle machine, même billet) et recharge l'arène quand l'hôte le demande.
func _relaunch() -> Node:
	var again: Node = fx.call("machine", "Guest2", net, Fixture.config())
	again.set("hello_override", {"hero_id": "breche"})   # réglage du menu : sans effet, la place garde son héros
	again.set("rejoin_ticket_path", TICKET)
	assert_int(int(again.call("join", "127.0.0.1"))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(again.get("state")) == NetSession.State.LOADING, 300)
	var arena := _guest_arena()
	guest_root = arena[0]
	guest_server = arena[1]
	guest_heroes = arena[3]
	again.call("attach_arena", arena[2], guest_heroes, guest_heroes[1])
	await fx.call("wait_until", func() -> bool:
		return int(again.get("state")) == NetSession.State.RUNNING and not bool(again.call("is_reconnecting")), 300)
	return again


func test_guest_whose_game_crashed_rejoins_its_slot_after_restarting() -> void:
	# Arrange : en partie, billet écrit ; l'hôte a un ennemi ; le héros de l'invité a niveau 4 et deux objets chez l'hôte
	assert_bool(await _start(["nuit_neon"])).is_true()
	var written: bool = await fx.call("wait_until", func() -> bool: return FileAccess.file_exists(TICKET))
	var foe := _enemy(2, Vector3(4.0, 0.0, 6.0))
	(host_heroes[1] as Node).set("level", 4)
	(host_heroes[1] as Node).set("items", [{"id": "lame_dentelee"}, {"id": "anneau_de_braise"}])
	var prof_before: RefCounted = guest.get("profile_sink")
	var match_id := str(prof_before.call("multi_id"))
	# Act : plantage (l'hôte voit la coupure), puis relance et retour
	await _crash_guest(true)
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	var again: Node = await _relaunch()
	await fx.call("frames", 10)
	# Assert : même emplacement, héros rendu chez l'hôte, état de son héros repris, monde de l'hôte, mutateurs
	assert_bool(written).is_true()
	assert_int(int(again.get("state"))).is_equal(NetSession.State.RUNNING)
	assert_int(int(again.get("my_slot"))).is_equal(GUEST_SLOT)
	assert_bool(bool(host.get("registry").call("is_absent", GUEST_SLOT))).is_false()
	assert_bool(bool(host_heroes[1].net_absent)).is_false()
	assert_dict(host.get("_cold_slots")).is_empty()
	var states: Array = (guest_heroes[1] as Node).get("loaded_states")
	assert_int(states.size()).is_equal(1)
	assert_int(((states[0] as Dictionary)["items"] as Array).size()).is_equal(2)
	# Le niveau arrive par l'état du joueur, comme pour un invité qui n'a jamais quitté
	assert_bool((states[0] as Dictionary).has("level")).is_false()
	var leveled: bool = await fx.call("wait_until", func() -> bool: return int((guest_heroes[1] as Node).get("level")) == 4)
	assert_bool(leveled).is_true()
	assert_object(_entity(again, foe)).is_not_null()
	assert_array(Array((guest_server.get("mutators") as RefCounted).get("ids"))).is_equal(["nuit_neon"])
	var prof: RefCounted = again.get("profile_sink")
	assert_array(prof.get("resumed")).is_equal([match_id])
	assert_array(prof.get("begun")).is_empty()
	# Ses entrées arrivent de nouveau à son héros chez l'hôte
	(server.get("inputs") as Dictionary).erase(GUEST_SLOT)
	for t in 6:
		again.call("_on_local_frame", Fixture.frame(2000 + t, Vector2(0, 1)))
		await get_tree().physics_frame
	var got: bool = await fx.call("wait_until", func() -> bool:
		return not ((server.get("inputs") as Dictionary).get(GUEST_SLOT, []) as Array).is_empty())
	assert_bool(got).is_true()
	foe.queue_free()
	assert_array(catcher.errors).is_empty()


func test_return_while_the_host_still_holds_the_old_link_is_refused_busy_and_keeps_the_ticket() -> void:
	# Arrange : en partie, billet écrit ; un autre joueur attend sa reconnexion : l'hôte accepte des connexions
	assert_bool(await _start()).is_true()
	await fx.call("wait_until", func() -> bool: return FileAccess.file_exists(TICKET))
	var old_peer: Variant = guest.get("_peer")
	await _crash_guest(false)
	Fixture.mp_of(host).refuse_new_connections = false
	var first: Node = fx.call("machine", "Guest2", net, Fixture.config())
	first.set("rejoin_ticket_path", TICKET)
	var codes: Array = []
	first.connect("refused", func(code: String, _g: String, _h: String) -> void: codes.append(code))
	# Act : retour pendant que l'hôte croit l'ancienne liaison vivante
	first.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool: return not codes.is_empty(), 300)
	var kept := FileAccess.file_exists(TICKET)
	var player_kept := not bool(host.get("registry").call("is_absent", GUEST_SLOT))
	# puis l'hôte voit la coupure, et le joueur réessaie
	(old_peer as MultiplayerPeer).close()
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	var again: Node = await _relaunch()
	# Assert : refus « place encore tenue » sans expulsion, billet gardé, puis la place est reprise
	assert_array(codes).is_equal(["rejoin_busy"])
	assert_bool(kept).is_true()
	assert_bool(player_kept).is_true()
	assert_int(int((first.get("profile_sink") as RefCounted).get("settled"))).is_equal(0)
	assert_int(int(again.get("state"))).is_equal(NetSession.State.RUNNING)
	assert_int(int(again.get("my_slot"))).is_equal(GUEST_SLOT)


func test_restarted_guest_waits_for_the_world_image_without_giving_up() -> void:
	# Arrange : un poste relancé qui vient de charger l'arène (retour après redémarrage, « go » reçu seul)
	var s: Node = fx.call("machine", "Alone", net, Fixture.config())
	s.set("role", "guest")
	s.set("state", NetSession.State.LOADING)
	s.set("_cold_rejoin", true)
	# Act : « go » de reprise, puis plusieurs images sans l'image complète du monde (gros message encore en route)
	s.call("_rpc_go", {"slots": [1, GUEST_SLOT], "tick": 10, "mutators": [], "resume": true, "hero": {}})
	await fx.call("frames", 5)
	# Assert : toujours en partie, en attente de l'image (pas d'abandon « l'hôte a quitté »)
	assert_int(int(s.get("state"))).is_equal(NetSession.State.RUNNING)
	assert_bool(bool(s.call("is_reconnecting"))).is_true()
	assert_float(float(s.call("reconnect_seconds_left"))).is_greater(1.0)


func test_a_failed_return_attempt_keeps_the_ticket_for_the_next_try() -> void:
	# Arrange : en partie ; jeu tué, l'hôte n'a pas encore vu la coupure (connexions refusées en partie)
	assert_bool(await _start()).is_true()
	await fx.call("wait_until", func() -> bool: return FileAccess.file_exists(TICKET))
	var old_peer: Variant = guest.get("_peer")
	await _crash_guest(false)
	var first: Node = fx.call("machine", "Guest2", net, Fixture.config())
	first.set("rejoin_ticket_path", TICKET)
	first.call("join", "127.0.0.1")
	var failed_once: bool = await fx.call("wait_until", func() -> bool:
		return int(first.get("state")) == NetSession.State.OFFLINE, 300)
	var kept := FileAccess.file_exists(TICKET)
	# Act : l'hôte voit la coupure, le joueur réessaie
	(old_peer as MultiplayerPeer).close()
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	var again: Node = await _relaunch()
	# Assert
	assert_bool(failed_once).is_true()
	assert_bool(kept).is_true()
	assert_int(int(again.get("state"))).is_equal(NetSession.State.RUNNING)
	assert_int(int(again.get("my_slot"))).is_equal(GUEST_SLOT)


func test_return_refused_after_the_grace_delay_settles_the_old_run_and_deletes_the_ticket() -> void:
	# Arrange : grâce de 0,2 s chez l'hôte (le billet, lui, vaut 60 s chez l'invité)
	assert_bool(await _start([], {"reconnect_grace_s": 0.2})).is_true()
	await fx.call("wait_until", func() -> bool: return FileAccess.file_exists(TICKET))
	await _crash_guest(true)
	await fx.call("wait_until", func() -> bool: return (server.get("left") as Array).has(GUEST_SLOT), 120)
	# Act : retour trop tard ; un autre joueur attend sa reconnexion (l'hôte accepte des connexions, le bonjour décide)
	Fixture.mp_of(host).refuse_new_connections = false
	var late: Node = fx.call("machine", "Guest2", net, Fixture.config())
	late.set("rejoin_ticket_path", TICKET)
	var codes: Array = []
	late.connect("refused", func(code: String, _g: String, _h: String) -> void: codes.append(code))
	late.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool: return not codes.is_empty(), 300)
	# Assert : refus (place plus gardée), billet effacé, progression d'avant comptée perdue
	assert_array(codes).is_equal(["bad_rejoin"])
	assert_bool(FileAccess.file_exists(TICKET)).is_false()
	assert_int(int((late.get("profile_sink") as RefCounted).get("settled"))).is_greater_equal(1)


func test_host_immobilises_the_hero_while_the_restarted_guest_reloads() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	await fx.call("wait_until", func() -> bool: return FileAccess.file_exists(TICKET))
	await _crash_guest(true)
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	# Act : le jeu relancé est accepté mais n'a pas fini de charger
	var again: Node = fx.call("machine", "Guest2", net, Fixture.config())
	again.set("rejoin_ticket_path", TICKET)
	again.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool: return int(again.get("state")) == NetSession.State.LOADING, 300)
	(server.get("inputs") as Dictionary).erase(GUEST_SLOT)
	for i in 30:
		await get_tree().physics_frame
	# Assert : son héros reste invulnérable et reçoit des trames immobiles
	var frames: Array = (server.get("inputs") as Dictionary).get(GUEST_SLOT, [])
	assert_bool(bool(host_heroes[1].net_absent)).is_true()
	assert_bool(frames.is_empty()).is_false()
	for f: RefCounted in frames:
		assert_vector(f.get("move")).is_equal(Vector2.ZERO)


func test_normal_end_of_the_session_deletes_the_rejoin_ticket() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	await fx.call("wait_until", func() -> bool: return FileAccess.file_exists(TICKET))
	# Act : départ volontaire
	guest.call("leave")
	# Assert
	assert_bool(FileAccess.file_exists(TICKET)).is_false()
