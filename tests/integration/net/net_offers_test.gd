extends GdUnitTestSuite
## Plan multijoueur E16a (relecture du 2026-11-22, constat élevé 2) : offres d'un invité avec une VRAIE MatchServer chez
## l'hôte. L'invité demande, l'hôte valide pour l'emplacement de l'expéditeur et répond ; rien n'est résolu ni ajouté
## chez l'invité avant la réponse. Offre d'autrui refusée ; objet au maximum refusé et carte remplacée ; relance en
## cours : cartes verrouillées, puis choix sur les nouvelles cartes ; carte périmée refusée ; demande sans réponse
## (coupée par la limite de débit) : l'offre se libère après le délai.

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")
const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")
const EventDirector := preload("res://src/gameplay/events/event_director.gd")
const RiftDirector := preload("res://src/gameplay/events/rift_director.gd")
const EventMirror := preload("res://src/net/event_mirror.gd")

const GUEST_SLOT := 2
const SEED := 20261122
## Objets réels : le premier est borné à 2 exemplaires (cas « au maximum »).
const BOUNDED := "gant_surcharge"
const PLAIN: Array[String] = ["lame_aiguisee", "bottes_legeres", "coeur_robuste"]

var fx: RefCounted
var net: RefCounted
var catcher: CoopFixture.ErrorCatcher
var host: Node
var guest: Node
var host_server: Node
var guest_server: Node
var host_root: Node3D
var guest_root: Node3D
var host_heroes: Array = []
var guest_heroes: Array = []
var answers: Array = []
var director: Node
var rift: Node
var mirror: Node


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	Rng.begin_match(SEED)
	answers = []


func after_test() -> void:
	OS.remove_logger(catcher)
	fx.call("cleanup")
	for n: Variant in [host_root, guest_root]:
		if is_instance_valid(n):
			(n as Node).free()
	NetSession.take_notice()


static func _item(id: String) -> Dictionary:
	for it: Dictionary in ItemDB.data().get("items", []):
		if str(it.get("id", "")) == id:
			return it.duplicate(true)
	return {"id": id}


func _items(ids: Array) -> Array:
	var out: Array = []
	for id: String in ids:
		out.append(_item(id))
	return out


func _heroes_for(server: Node, parent: Node) -> Array:
	var out: Array = []
	for s in [1, GUEST_SLOT]:
		var h := Fixture.OfferHero.new()
		h.slot = s
		parent.add_child(h)
		server.call("register_hero", h)
		out.append(h)
	return out


## Hôte (vraie MatchServer en coop) et invité (vraie MatchServer en miroir) en partie.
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
	host_server = MatchServerScript.new()
	host_server.set("team_mode", "coop")
	host_root.add_child(host_server)
	host_heroes = _heroes_for(host_server, host_root)
	# Événements de l'hôte : les vrais directeurs, rangés dans son directeur de vagues (relayés à l'attache)
	var host_wm := Fixture.FakeWaveManager.new()
	host_wm.name = "WaveManager"
	host_root.add_child(host_wm)
	director = EventDirector.new()
	director.call("setup", host_server, "complete")
	host_root.add_child(director)
	rift = RiftDirector.new()
	rift.call("setup", host_server, "complete")
	host_root.add_child(rift)
	host_wm.set("events", director)
	host_wm.set("rift", rift)
	guest_root = Node3D.new()
	add_child(guest_root)
	guest_server = MatchServerScript.new()
	guest_root.add_child(guest_server)
	var wm := Fixture.FakeWaveManager.new()
	wm.name = "WaveManager"
	wm.set("server", guest_server)
	mirror = EventMirror.new()
	guest_root.add_child(mirror)
	wm.set("events", mirror)
	wm.set("rift", mirror)
	guest_root.add_child(wm)
	guest_heroes = _heroes_for(guest_server, guest_root)
	assert_int(int(host.call("start_match", "tranche", "normal", SEED))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", wm, guest_heroes, null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	host.call("attach_match", host_server)
	var ok: bool = await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.RUNNING)
	guest_server.connect("offer_request_resolved", func(sl: int, id: int, kind: String, accepted: bool, why: String) -> void:
		answers.append([sl, id, kind, accepted, why]))
	return ok


## Offre `items` réservée par l'hôte pour `slot`, arrivée chez l'invité si c'est la sienne. Renvoie son identifiant.
func _reserve(slot: int, items: Array) -> int:
	var id := int((host_server.get("offers") as RefCounted).call("register", slot, items))
	host_server.emit_signal("offer_reserved", slot, id)
	if slot == GUEST_SLOT:
		await fx.call("wait_until", func() -> bool:
			return bool((guest_server.get("offers") as RefCounted).call("has_offer", id)))
	return id


func _guest_items(id: int) -> Array:
	var out: Array = []
	for it: Dictionary in guest_server.call("offer_info", id).get("items", []):
		out.append(str(it["id"]))
	return out


func test_guest_choice_is_applied_by_the_real_host_only_after_its_answer() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var id: int = await _reserve(GUEST_SLOT, _items(PLAIN))
	# Act
	var sent: Dictionary = guest_server.call("request_offer_choice", GUEST_SLOT, id, 1)
	var before_answer: Array = (guest_heroes[1].get("picked") as Array).duplicate()
	await fx.call("wait_until", func() -> bool: return not answers.is_empty())
	# Assert : l'hôte a donné l'objet au héros de l'emplacement 2, l'invité le montre APRÈS la réponse
	assert_str(str(sent["reason"])).is_equal("sent")
	assert_array(before_answer).is_empty()
	assert_array(answers).is_equal([[GUEST_SLOT, id, "choice", true, ""]])
	assert_array(host_heroes[1].get("picked")).is_equal([PLAIN[1]])
	assert_array(host_heroes[0].get("picked")).is_empty()
	assert_array(guest_heroes[1].get("picked")).is_equal([PLAIN[1]])
	assert_array(catcher.errors).is_empty()


func test_another_players_offer_is_refused_by_the_host() -> void:
	# Arrange : une offre de l'hôte (emplacement 1) ; l'invité forge une demande sur elle
	assert_bool(await _start()).is_true()
	var id: int = await _reserve(1, _items(PLAIN))
	# Act
	guest.call("send_request", "offer_choice", {"id": id, "index": 0, "item": PLAIN[0]})
	await fx.call("wait_until", func() -> bool: return not answers.is_empty())
	# Assert
	assert_array(answers).is_equal([[GUEST_SLOT, id, "choice", false, "wrong_slot"]])
	assert_array(host_heroes[0].get("picked")).is_empty()
	assert_array(host_heroes[1].get("picked")).is_empty()
	assert_str(str((host_server.get("offers") as RefCounted).call("refusal", 1, id))).is_empty()
	assert_array(catcher.errors).is_empty()


## Audit 2026-12-04 point 68 : une demande sur l'offre d'un autre joueur avec une carte qui ne correspond pas n'est pas
## « périmée » : refus « wrong_slot », et l'offre de l'autre joueur n'est PAS envoyée à l'invité.
func test_stale_choice_on_another_players_offer_is_refused_without_sending_that_offer() -> void:
	# Arrange : une offre de l'hôte (emplacement 1) ; l'invité forge une demande avec une carte inconnue
	assert_bool(await _start()).is_true()
	var id: int = await _reserve(1, _items(PLAIN))
	# Act
	guest.call("send_request", "offer_choice", {"id": id, "index": 0, "item": "carte_inconnue"})
	await fx.call("wait_until", func() -> bool: return not answers.is_empty())
	await get_tree().physics_frame
	# Assert
	assert_array(answers).is_equal([[GUEST_SLOT, id, "choice", false, "wrong_slot"]])
	assert_bool(bool((guest_server.get("offers") as RefCounted).call("has_offer", id))).is_false()
	assert_array(catcher.errors).is_empty()


func test_maxed_item_is_refused_by_the_host_and_its_card_replaced() -> void:
	# Arrange : chez l'hôte, le héros de l'invité a déjà le gant 2 fois (l'invité ne le sait pas encore)
	assert_bool(await _start()).is_true()
	(host_heroes[1].get("inventory") as Dictionary)[BOUNDED] = 2
	var id: int = await _reserve(GUEST_SLOT, _items([BOUNDED, PLAIN[0], PLAIN[1]]))
	# Act
	guest_server.call("request_offer_choice", GUEST_SLOT, id, 0)
	await fx.call("wait_until", func() -> bool: return not answers.is_empty())
	# Assert : refus « maxed », carte remplacée chez l'hôte ET chez l'invité, rien d'ajouté
	assert_array(answers).is_equal([[GUEST_SLOT, id, "choice", false, "maxed"]])
	assert_bool(_guest_items(id).has(BOUNDED)).is_false()
	assert_array(_guest_items(id)).is_equal((host_server.call("offer_info", id)["items"] as Array).map(
		func(it: Dictionary) -> String: return str(it["id"])))
	assert_array(host_heroes[1].get("picked")).is_empty()
	assert_array(guest_heroes[1].get("picked")).is_empty()
	assert_array(catcher.errors).is_empty()


func test_reroll_in_flight_locks_the_cards_then_the_new_cards_are_chosen() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var id: int = await _reserve(GUEST_SLOT, _items(PLAIN))
	# Act : relance, puis clic sur une carte avant le retour des nouvelles cartes
	var rolled: Dictionary = guest_server.call("request_reroll", GUEST_SLOT, id)
	var early: Dictionary = guest_server.call("request_offer_choice", GUEST_SLOT, id, 0)
	await fx.call("wait_until", func() -> bool: return not answers.is_empty())
	var new_items := _guest_items(id)
	# … une demande périmée (anciennes cartes) est refusée par l'hôte
	guest.call("send_request", "offer_choice", {"id": id, "index": 0, "item": "carte_perimee"})
	await fx.call("wait_until", func() -> bool: return answers.size() == 2)
	var chosen: Dictionary = guest_server.call("request_offer_choice", GUEST_SLOT, id, 0)
	await fx.call("wait_until", func() -> bool: return answers.size() == 3)
	# Assert
	assert_str(str(rolled["reason"])).is_equal("sent")
	assert_str(str(early["reason"])).is_equal("pending")
	assert_array(answers[0]).is_equal([GUEST_SLOT, id, "reroll", true, ""])
	assert_array(new_items).is_equal((host_server.call("offer_info", id)["items"] as Array).map(
		func(it: Dictionary) -> String: return str(it["id"])))
	assert_array(answers[1]).is_equal([GUEST_SLOT, id, "choice", false, "stale"])
	assert_str(str(chosen["reason"])).is_equal("sent")
	assert_array(answers[2]).is_equal([GUEST_SLOT, id, "choice", true, ""])
	assert_array(host_heroes[1].get("picked")).is_equal([new_items[0]])
	assert_array(catcher.errors).is_empty()


## Demande sans réponse (coupée par la limite de débit de l'hôte) : verrouillée, puis libre après le délai.
class SilentRemote extends RefCounted:
	var sent := 0

	func send_request(_kind: String, _args: Dictionary) -> void:
		sent += 1


func test_unanswered_request_frees_the_offer_after_the_delay() -> void:
	# Arrange : miroir seul, une demande qui ne reçoit jamais de réponse
	var server: Node = auto_free(MatchServerScript.new())
	var silent := SilentRemote.new()
	server.set("remote", silent)
	server.set("remote_pending_ms", 120)
	(server.get("offers") as RefCounted).call("adopt", 5, GUEST_SLOT, _items(PLAIN))
	# Act
	var first: Dictionary = server.call("request_offer_choice", GUEST_SLOT, 5, 0)
	var locked: Dictionary = server.call("request_offer_choice", GUEST_SLOT, 5, 1)
	await get_tree().create_timer(0.2).timeout
	var freed: Dictionary = server.call("request_offer_choice", GUEST_SLOT, 5, 1)
	# Assert
	assert_array([first["reason"], locked["reason"], freed["reason"]]).is_equal(["sent", "pending", "sent"])
	assert_int(silent.sent).is_equal(2)


## Audit 2026-12-04 point 69 : l'hôte quitte la session, l'étal du Marchand change ensuite (directeur encore vivant) :
## aucune erreur (la fonction branchée à `merchant_changed` ne lit plus `registry`, remis à nul).
func test_merchant_change_after_the_host_left_raises_no_error() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	host.call("leave", true)
	await get_tree().physics_frame
	# Act
	director.emit_signal("merchant_changed")
	await get_tree().physics_frame
	# Assert
	assert_array(catcher.errors).is_empty()


func _guest_poi(node_name: String) -> Node:
	for n in guest_root.get_children():
		if n.name.begins_with(node_name) and n.get_script() == preload("res://src/gameplay/events/event_poi.gd"):
			return n
	return null


func test_merchant_reaches_the_guest_and_its_purchase_is_made_by_the_host() -> void:
	# Arrange : l'hôte pose le Marchand ; le héros de l'invité a 500 or chez l'hôte
	assert_bool(await _start()).is_true()
	host_server.set("_economy_on", true)
	host_server.call("grant", GUEST_SLOT, {"gold": 500})
	assert_bool(bool(director.call("start_event", "marchand_louche"))).is_true()
	var opened: Array = []
	mirror.connect("merchant_requested", func(sl: int) -> void: opened.append(sl))
	var bought: Array = []
	mirror.connect("buy_answered", func(ok: bool, why: String) -> void: bought.append([ok, why]))
	var ready := func() -> bool:
		var gold := int((guest_server.call("wallet", GUEST_SLOT) as RefCounted).call("amount", "gold"))
		return _guest_poi("EventMerchant") != null and str(mirror.get("active_kind")) == "merchant" and gold >= 500
	await fx.call("wait_until", ready)
	# Act 1 : chez l'hôte, le héros de l'invité arrive à l'étal et Interagit (sa trame) : SON étal s'ouvre chez lui
	var host_poi: Node = director.call("poi")
	for pair: Array in [[host_poi, host_heroes[1]], [_guest_poi("EventMerchant"), guest_heroes[1]]]:
		(pair[1] as Node).add_to_group("player")
		(pair[0] as Node).call("_set_hero", pair[1], true)   # le héros de l'invité se tient à l'étal (des deux côtés)
	director.call("open_merchant", host_heroes[1])
	await fx.call("wait_until", func() -> bool: return not opened.is_empty())
	var stock: Array = mirror.call("stock_of", GUEST_SLOT)
	var price := int((stock[0] as Dictionary)["price"])
	var gold_before := int((host_server.call("wallet", GUEST_SLOT) as RefCounted).call("amount", "gold"))
	var item_id := str(((stock[0] as Dictionary)["item"] as Dictionary)["id"])
	# Act 2 : il achète le premier objet depuis l'étal de son poste
	var sent: Dictionary = mirror.call("request_buy", guest_heroes[1], 0)
	await fx.call("wait_until", func() -> bool: return not bought.is_empty())
	await fx.call("wait_until", func() -> bool: return bool((mirror.call("stock_of", GUEST_SLOT)[0] as Dictionary)["sold"]))
	# Assert : l'étal est le sien (celui de l'emplacement 2), l'hôte a payé avec SON or et donné l'objet à SON héros
	assert_array(opened).is_equal([GUEST_SLOT])
	assert_array(stock.map(func(e: Dictionary) -> String: return str(e["item"]["id"]))).is_equal(
		(director.call("stock_of", GUEST_SLOT) as Array).map(func(e: Dictionary) -> String: return str(e["item"]["id"])))
	assert_str(str(sent["reason"])).is_empty()
	assert_array(bought).is_equal([[true, ""]])
	assert_array(host_heroes[1].get("picked")).is_equal([item_id])
	assert_array(host_heroes[0].get("picked")).is_empty()
	assert_int(int((host_server.call("wallet", GUEST_SLOT) as RefCounted).call("amount", "gold"))).is_equal(gold_before - price)
	assert_array(catcher.errors).is_empty()


func test_altar_and_rift_portal_appear_on_the_guest() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	var announced: Array = []
	mirror.connect("event_announced", func(id: String, _l: String, _s: String) -> void: announced.append(id))
	var rift_news: Array = []
	mirror.connect("rift_announced", func(label: String, _s: String) -> void: rift_news.append(label))
	# Act : l'Autel du Pacte, puis le portail de la Faille et son annonce
	director.call("start_event", "autel_pacte")
	rift.call("_spawn_portal")
	rift.emit_signal("rift_announced", "LA FAILLE", "Une vague plus dure")
	var shown := func() -> bool:
		return _guest_poi("EventAltar") != null and _guest_poi("RiftPortal") != null and not rift_news.is_empty()
	await fx.call("wait_until", shown)
	# Assert
	assert_array(announced).is_equal(["autel_pacte"])
	assert_str(str(mirror.get("active_kind"))).is_equal("altar")
	assert_bool(bool(mirror.call("portal_open"))).is_true()
	assert_int(_guest_poi("RiftPortal").get_child_count()).is_greater(2)   # zone, colonne, voile tournant…
	assert_str(str(_guest_poi("EventAltar").get("interact_method"))).is_equal("noop")
	assert_str(str(mirror.call("altar_prompt", guest_heroes[1]))).contains("%")
	# … et l'événement retiré chez l'hôte disparaît chez l'invité
	director.call("clear", "expired")
	await fx.call("wait_until", func() -> bool: return _guest_poi("EventAltar") == null)
	assert_str(str(mirror.get("active_kind"))).is_empty()
	assert_array(catcher.errors).is_empty()
