extends GdUnitTestSuite
## Lot 8 du Débordement (Story PVP-LOT8 ; GDD multijoueur-pvp.md D5) dans la vraie arène : le mini-boss envoyable
## attend l'accord d'un allié, arrive chez l'adversaire derrière son annonce en volume, pèse 4 dans la pression et a
## sa recharge propre ; la première partie guidée montre chaque consigne une seule fois et l'inscrit au profil.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const Guide := preload("res://src/ui/pvp/pvp_guide_model.gd")

## Mini-boss ouvert (6:00), hors Brèche.
const CLOCK_MINIBOSS := 400.0
const RICH := 500.0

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


func _start(offset := CLOCK_MINIBOSS) -> Node:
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


func _minibosses(zone: String) -> Array:
	return get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool:
		return str(e.get_meta("pvp_zone", "")) == zone and bool(e.get_meta("pvp_miniboss", false)))


func _entry(director: Node, team: String) -> Dictionary:
	for e: Dictionary in director.call("menu_entries", team):
		if str(e["kind"]) == "miniboss":
			return e
	return {}


func test_miniboss_waits_for_ally_then_arrives_behind_its_announce() -> void:
	var director := await _start()
	var deb: Dictionary = director.get("deb")
	_bank(director)["rouge"] = RICH
	var entry := _entry(director, "rouge")
	assert_bool(bool(entry["ok"])).is_true()
	assert_bool(bool(entry["confirm"])).is_true()   # plus de 30 Rancune : l'allié doit dire oui
	var price := float(entry["price"])
	var incoming: Array = []
	director.connect("miniboss_incoming", func(sender: String, target: String, _pos: Vector3, delay_s: float) -> void:
		incoming.append([sender, target, delay_s]))
	var r: Dictionary = director.call("request_send", "rouge", "miniboss", "", 1)
	assert_str(str(r["reason"])).is_equal("confirm")
	assert_float(float(_bank(director)["rouge"])).is_equal(RICH)
	assert_str(str((director.call("confirm_send", "rouge", 1) as Dictionary)["reason"])).is_equal("self")
	# le bot allié confirme après `confirm.bot_delay_s`
	for i in 120:
		if (director.call("pending_send", "rouge") as Dictionary).is_empty():
			break
		await get_tree().physics_frame
	assert_dict(director.call("pending_send", "rouge")).is_empty()
	assert_float(float(_bank(director)["rouge"])).is_equal_approx(RICH - price, 0.01)
	# l'annonce est posée tout de suite, le monstre pas encore : le camp visé a `arrive_delay_s` pour se placer
	assert_int(incoming.size()).is_equal(1)
	assert_array(incoming[0]).is_equal(["rouge", "bleu", Rules.send_arrive_delay("miniboss", deb)])
	assert_object(arena.find_child("PvpMinibossArrival", true, false)).is_not_null()
	assert_array(_minibosses("bleu")).is_empty()
	for i in 600:
		if not _minibosses("bleu").is_empty():
			break
		await get_tree().physics_frame
	var sent := _minibosses("bleu")
	assert_int(sent.size()).is_equal(1)
	var boss := sent[0] as Node
	assert_str(str(boss.get("enemy_id"))).is_equal("fissureur")
	assert_bool(bool(boss.get("is_elite"))).is_true()
	assert_str(str(boss.get_meta("pvp_sent_by", ""))).is_equal("rouge")
	assert_float(float(boss.get_meta("visual_scale_mult", 1.0))).is_equal(float((deb["sends"] as Dictionary)["miniboss"]["scale_mult"]))
	# il pèse 4 crans à lui seul dans la pression de la moitié visée
	assert_float(Rules.overflow_weight(true, true, deb)).is_equal(float((deb["overflow_weight"] as Dictionary)["miniboss"]))
	assert_array(_minibosses("rouge")).is_empty()


func test_miniboss_has_its_own_cooldown() -> void:
	var director := await _start()
	var deb_copy: Dictionary = (director.get("deb") as Dictionary).duplicate(true)
	director.set("deb", deb_copy)
	(director.get("state") as RefCounted).set("cfg", deb_copy)
	(deb_copy["confirm"] as Dictionary)["above_rancune"] = 9999.0   # ici on ne teste pas l'accord
	_bank(director)["rouge"] = RICH
	var first: Dictionary = director.call("request_send", "rouge", "miniboss", "", 1)
	assert_bool(bool(first["ok"])).is_true()
	# la recharge commune passée (7 s), le mini-boss reste en recharge propre, pas la Meute
	var wait_ticks := int((float(deb_copy["troll_cooldown_s"]) + 0.5) * 60.0)
	for i in wait_ticks:
		await get_tree().physics_frame
	var again: Dictionary = director.call("request_send", "rouge", "miniboss", "", 1)
	assert_bool(bool(again["ok"])).is_false()
	assert_str(str(again["reason"])).is_equal("cooldown")
	var entry := _entry(director, "rouge")
	assert_str(str(entry["reason"])).is_equal("cooldown")
	assert_float(float(entry["cooldown_left"])).is_greater(float(deb_copy["miniboss_cooldown_s"]) - 20.0)
	# (la Meute peut être refusée pour une autre raison, moitié pleine par exemple : seule sa recharge compte ici)
	assert_float(float(director.call("send_ready_in", "rouge", "pack", float(director.call("clock"))))).is_equal(0.0)
	assert_str(str((director.call("request_send", "rouge", "pack", "", 1) as Dictionary).get("reason", ""))).is_not_equal("cooldown")


func test_miniboss_is_closed_before_its_opening() -> void:
	var director := await _start(200.0)
	_bank(director)["rouge"] = RICH
	var entry := _entry(director, "rouge")
	assert_bool(bool(entry["ok"])).is_false()
	assert_bool(bool((director.call("request_send", "rouge", "miniboss", "", 1) as Dictionary)["ok"])).is_false()
	assert_dict(director.call("pending_send", "rouge")).is_empty()


## Première partie guidée : la consigne sort dans sa zone, une seule fois, et son drapeau part au profil.
func test_first_match_hint_shows_once_and_is_saved() -> void:
	var director := await _start(0.0)
	var hud: Node = arena.get_node("DebordementHud")
	var feed: RefCounted = hud.get("feed")
	var flag := str(Guide.flag_of("defend"))
	assert_bool(bool(ProfileService.guide_seen(flag))).is_false()
	for i in 600:
		if bool(ProfileService.guide_seen(flag)):
			break
		await get_tree().process_frame
	assert_bool(bool(ProfileService.guide_seen(flag))).is_true()
	var lines: Array = feed.call("lines", "guide")
	assert_int(lines.size()).is_equal(1)
	assert_str(str((lines[0] as Dictionary)["title"])).is_equal(tr("pvp.guide.defend"))
	assert_bool(float(director.call("clock")) >= 3.0).is_true()
	# un HUD neuf sur le même profil (partie suivante) ne la remontre pas
	var seen: Array = ProfileService.guides_seen()
	var next: RefCounted = Guide.new((hud.get("cfg") as Dictionary)["guide"], seen)
	var hint: Dictionary = next.call("tick", 0.1, {"clock": 30.0})
	assert_str(str(hint.get("id", ""))).is_not_equal("defend")


## Mini-boss reçu dans MA moitié : bandeau à compte à rebours sous l'horloge, qui tombe quand le monstre sort de terre.
func test_incoming_miniboss_banner_counts_down_and_leaves_on_arrival() -> void:
	var director := await _start()
	var deb_copy: Dictionary = (director.get("deb") as Dictionary).duplicate(true)
	director.set("deb", deb_copy)
	(director.get("state") as RefCounted).set("cfg", deb_copy)
	(deb_copy["confirm"] as Dictionary)["above_rancune"] = 9999.0   # ici on ne teste pas l'accord
	var hud: Node = arena.get_node("DebordementHud")
	var feed: RefCounted = hud.get("feed")
	var mine := str(director.call("local_team_now"))
	var theirs := Rules.other(mine)
	_bank(director)[theirs] = RICH
	assert_bool(bool((director.call("request_send", theirs, "miniboss", "", 0) as Dictionary)["ok"])).is_true()
	await get_tree().process_frame
	var banner := (feed.call("lines", "breach") as Array).filter(func(e: Dictionary) -> bool:
		return str(e["kind"]) == "miniboss_in")
	assert_int(banner.size()).is_equal(1)
	var first := str((banner[0] as Dictionary)["title"])
	assert_str(first).is_equal(tr("pvp.msg.miniboss_in").format({"s": ceili(Rules.send_arrive_delay("miniboss", deb_copy))}))
	for i in 600:
		if not _minibosses(mine).is_empty():
			break
		await get_tree().process_frame
	assert_array(_minibosses(mine)).is_not_empty()
	await get_tree().process_frame
	var left := (feed.call("lines", "breach") as Array).filter(func(e: Dictionary) -> bool:
		return str(e["kind"]) == "miniboss_in")
	assert_array(left).is_empty()
