extends GdUnitTestSuite
## Lot 5 du Débordement (Story PVP-LOT5 ; GDD multijoueur-pvp.md D5 anti-sabotage, CA-P17) dans la vraie arène :
## un envoi de plus de 30 Rancune attend la confirmation d'un allié (le bot allié confirme seul), le demandeur ne se
## confirme pas lui-même, l'attente expire sans débit, l'affixe choisi du Champion est celui qui arrive.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## Champion ouvert (3:00), hors Brèche.
const CLOCK_CHAMPION := 200.0
const RICH := 500.0
const CHEAP_LIMIT := 30.0

var arena: Node
var fixture: RefCounted


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	PvpHeroCombat.reset_match_state()


func _start(offset := CLOCK_CHAMPION) -> Node:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", offset)
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	var director: Node = arena.get_node("DebordementDirector")
	director.set("auto_send_teams", [] as Array[String])
	return director


func _bank(director: Node) -> Dictionary:
	return (director.get("state") as RefCounted).get("rancune")


## Rend le Champion cher (au-delà du seuil de confirmation) sans dépendre de la vague en cours.
func _make_champion_expensive(director: Node) -> void:
	var deb: Dictionary = director.get("deb")
	(deb["troll_costs"] as Dictionary)["champion"] = 80
	(deb["troll_costs"] as Dictionary)["pack"] = 7


func _champions(zone: String) -> Array:
	return get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool:
		return str(e.get_meta("pvp_zone", "")) == zone and e.has_meta("pvp_sent_by") and bool(e.get("is_elite")))


func test_expensive_send_waits_for_ally_then_bot_ally_confirms() -> void:
	var director := await _start()
	var deb_copy: Dictionary = (director.get("deb") as Dictionary).duplicate(true)
	director.set("deb", deb_copy)
	(director.get("state") as RefCounted).set("cfg", deb_copy)
	_make_champion_expensive(director)
	_bank(director)["rouge"] = RICH
	var pendings: Array = []
	director.connect("send_pending_changed", func(team: String, p: Dictionary) -> void: pendings.append([team, p]))
	var r: Dictionary = director.call("request_send", "rouge", "champion", "blinde", 1)
	assert_bool(bool(r["ok"])).is_false()
	assert_str(str(r["reason"])).is_equal("confirm")
	assert_float(float(_bank(director)["rouge"])).is_equal(RICH)   # rien de débité tant que l'allié n'a pas confirmé
	assert_array(_champions("bleu")).is_empty()
	var pending: Dictionary = director.call("pending_send", "rouge")
	assert_str(str(pending["kind"])).is_equal("champion")
	assert_str(str(pending["affix"])).is_equal("blinde")
	assert_int(int(pending["bot"])).is_not_equal(0)   # en solo contre bots : l'allié bot confirmera
	# le demandeur ne se confirme pas lui-même
	assert_str(str((director.call("confirm_send", "rouge", 1) as Dictionary)["reason"])).is_equal("self")
	# un 2e envoi pendant l'attente est refusé
	assert_str(str((director.call("request_send", "rouge", "pack", "", 1) as Dictionary)["reason"])).is_equal("pending")
	# le bot allié confirme après `confirm.bot_delay_s` (1 s = 60 ticks)
	for i in 90:
		await get_tree().physics_frame
	assert_dict(director.call("pending_send", "rouge")).is_empty()
	assert_float(float(_bank(director)["rouge"])).is_less(RICH)
	# le monstre sort de son repère d'apparition quelques instants plus tard
	for i in 600:
		if not _champions("bleu").is_empty():
			break
		await get_tree().physics_frame
	var sent := _champions("bleu")
	assert_int(sent.size()).is_equal(1)
	assert_str(str((sent[0] as Node).get("affix"))).is_equal("blinde")   # l'affixe choisi, pas « rapide »
	assert_int(pendings.size()).is_equal(2)   # posée puis levée


func test_cheap_send_leaves_at_once_and_solo_team_never_waits() -> void:
	var director := await _start()
	var deb_copy: Dictionary = (director.get("deb") as Dictionary).duplicate(true)
	director.set("deb", deb_copy)
	(director.get("state") as RefCounted).set("cfg", deb_copy)
	_make_champion_expensive(director)
	_bank(director)["rouge"] = RICH
	var price := float(((director.call("menu_entries", "rouge") as Array)[0] as Dictionary)["price"])
	assert_float(price).is_less_equal(CHEAP_LIMIT)
	var r: Dictionary = director.call("request_send", "rouge", "pack", "", 1)
	assert_bool(bool(r["ok"])).is_true()
	assert_dict(director.call("pending_send", "rouge")).is_empty()
	# équipe réduite à 1 héros : le Champion cher part sans confirmation
	_bank(director)["bleu"] = RICH
	var server: Node = director.get("server")
	var blues: Array = (server.call("heroes") as Array).filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == "bleu")
	(blues[1] as Node).set("pvp_team", "")
	var solo: Dictionary = director.call("request_send", "bleu", "champion", "instable", int((blues[0] as Node).get("slot")))
	assert_bool(bool(solo["ok"])).is_true()
	assert_str(str(solo["affix"])).is_equal("instable")


func test_unconfirmed_send_expires_without_debit() -> void:
	var director := await _start()
	var deb_copy: Dictionary = (director.get("deb") as Dictionary).duplicate(true)
	director.set("deb", deb_copy)
	(director.get("state") as RefCounted).set("cfg", deb_copy)
	_make_champion_expensive(director)
	(deb_copy["confirm"] as Dictionary)["window_s"] = 0.5
	(deb_copy["confirm"] as Dictionary)["bot_delay_s"] = 99.0   # l'allié ne confirme pas à temps
	_bank(director)["rouge"] = RICH
	var refusals: Array = []
	director.connect("send_resolved", func(_t: String, _k: String, ok: bool, reason: String) -> void:
		if not ok:
			refusals.append(reason))
	director.call("request_send", "rouge", "champion", "rapide", 1)
	for i in 60:
		await get_tree().physics_frame
	assert_dict(director.call("pending_send", "rouge")).is_empty()
	assert_float(float(_bank(director)["rouge"])).is_equal(RICH)
	assert_array(_champions("bleu")).is_empty()
	assert_array(refusals).contains(["unconfirmed"])
	assert_str(str((director.call("confirm_send", "rouge", 2) as Dictionary)["reason"])).is_equal("none")


## HUD PvP v3 dans la vraie arène : le menu se pilote au clavier et à la manette, l'affixe choisi part avec le Champion,
## le HUD de combat ne montre plus le numéro de vague ni les fiches coop, les messages vont dans leur zone.
func test_hud_menu_navigation_affix_and_quiet_combat_hud() -> void:
	var director := await _start()
	_bank(director)["rouge"] = RICH
	var hud: Node = arena.get_node("DebordementHud")
	for i in 40:
		await get_tree().process_frame
	assert_object(hud.get("top")).is_not_null()
	assert_bool(bool(hud.call("is_menu_open"))).is_false()
	hud.call("open_menu", true)
	# manette : croix droite ×4 → Champion ; croix bas → affixe suivant (Blindé)
	for i in 4:
		var right := InputEventJoypadButton.new()
		right.button_index = JOY_BUTTON_DPAD_RIGHT
		right.pressed = true
		hud.call("_unhandled_input", right)
	var down := InputEventJoypadButton.new()
	down.button_index = JOY_BUTTON_DPAD_DOWN
	down.pressed = true
	hud.call("_unhandled_input", down)
	assert_int(int(hud.get("_cursor"))).is_equal(4)
	assert_str(str(hud.call("selected_affix"))).is_equal("blinde")
	# clavier : flèche gauche puis droite revient sur le Champion ; Entrée envoie (prix ≤ 30 à la vague 1 : départ direct)
	for code: int in [KEY_LEFT, KEY_RIGHT, KEY_ENTER]:
		var key := InputEventKey.new()
		key.physical_keycode = code
		key.pressed = true
		hud.call("_unhandled_input", key)
	for i in 600:
		if not _champions("bleu").is_empty():
			break
		await get_tree().physics_frame
	var sent := _champions("bleu")
	assert_int(sent.size()).is_equal(1)
	assert_str(str((sent[0] as Node).get("affix"))).is_equal("blinde")
	var feed: RefCounted = hud.get("feed")
	assert_int((feed.call("lines", "feed") as Array).size()).is_greater(0)   # « Champion Blindé envoyé »
	# le HUD de combat se tait : plus de « Vague 1 / 999 », plus de fiches coop
	for i in 40:
		await get_tree().process_frame
	var combat_hud: Node = arena.get_node("HUD")
	assert_bool((combat_hud.get("wave_label") as CanvasItem).visible).is_false()
	var allies := combat_hud.find_child("HudAllies", true, false) as CanvasItem
	if allies != null:
		assert_bool(allies.visible).is_false()
	# les deux lectures de la Foreuse : PV (ratio) et crans (seuil en vigueur lu dans le directeur)
	var state: Dictionary = (hud.get("top") as Control).get("state")
	var notches: Dictionary = (state["mine"] as Dictionary)["notches"]
	assert_int(int(notches["limit"])).is_equal(ceili(float(director.call("overflow_threshold_now"))))
	assert_float(float((state["mine"] as Dictionary)["ratio"])).is_equal(1.0)


## Juge du lot 5, P0-2 : la demande d'un allié se confirme menu FERMÉ (Entrée ou A), sans ouvrir le menu d'envois.
func test_ally_request_is_confirmed_with_menu_closed() -> void:
	var director := await _start()
	var deb_copy: Dictionary = (director.get("deb") as Dictionary).duplicate(true)
	director.set("deb", deb_copy)
	(director.get("state") as RefCounted).set("cfg", deb_copy)
	_make_champion_expensive(director)
	(deb_copy["confirm"] as Dictionary)["bot_delay_s"] = 99.0   # ici c'est le joueur de ce poste qui confirme
	_bank(director)["rouge"] = RICH
	var hud: Node = arena.get_node("DebordementHud")
	var mates: Array = (director.get("server").call("heroes") as Array).filter(func(h: Node) -> bool:
		return str(h.get("pvp_team")) == "rouge" and not bool(h.get("is_local")))
	var ally_slot := int((mates[0] as Node).get("slot"))
	director.call("request_send", "rouge", "champion", "instable", ally_slot)
	assert_dict(director.call("pending_send", "rouge")).is_not_empty()
	for i in 5:
		await get_tree().process_frame
	assert_bool(bool(hud.call("is_menu_open"))).is_false()
	assert_dict((hud.get("overlay") as Control).get("state")["confirm"]).is_not_empty()   # demande affichée au centre bas
	var key := InputEventKey.new()
	key.physical_keycode = KEY_ENTER
	key.pressed = true
	hud.call("_unhandled_input", key)
	assert_dict(director.call("pending_send", "rouge")).is_empty()
	assert_float(float(_bank(director)["rouge"])).is_less(RICH)
	assert_bool(bool(hud.call("is_menu_open"))).is_false()
