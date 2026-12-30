extends GdUnitTestSuite
## Débordement en ligne vu de l'INVITÉ (reste des lots 8 et 10 du plan PvP ; GDD `multijoueur-pvp.md` D5) : le miroir
## (`debordement_mirror.gd`) rejoue ce que le directeur montre chez l'hôte (demande d'accord d'un allié, affixe, Rancune
## gagnée, mini-boss annoncé, Chair lourde) et le HUD du mode, branché sur lui, marche sans erreur : un envoi et un
## accord partent chez l'hôte. Sans réseau : l'hôte est remplacé par un enregistreur de demandes.

const MirrorScript := preload("res://src/gameplay/pvp/debordement_mirror.gd")
const DirectorScript := preload("res://src/gameplay/pvp/debordement_director.gd")
const HudScript := preload("res://src/ui/debordement_hud.gd")
const Codec := preload("res://src/net/pvp_state_codec.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")

const LOCAL_SLOT := 2
const ALLY_SLOT := 4
const HP_MAX := 1200.0
const RANCUNE_START := 10.0
const RANCUNE_AFTER := 16.0
const PRICE := 34.0
const WINDOW_S := 5.0
const MINIBOSS_DELAY_S := 2.5
const MINIBOSS_X := 4.0
const MINIBOSS_Z := -20.0
const FRAMES := 4


## Session de l'invité : garde les demandes envoyées à l'hôte.
class FakeRemote extends RefCounted:
	var sent: Array = []

	func send_request(kind: String, args: Dictionary) -> void:
		sent.append([kind, args])


class FakeServer extends Node:
	var hero_list: Array = []

	func heroes() -> Array:
		return hero_list


class Hero extends Node3D:
	var slot := 0
	var pvp_team := ""
	var is_local := false
	var stat_block: RefCounted
	var hero_id := "fantassin"
	var health := 100.0
	var max_health := 100.0
	var _dead := false


var catcher: CoopFixture.ErrorCatcher
var root: Node3D
var server: FakeServer
var mirror: Node
var remote: FakeRemote
var local: Hero
var ally: Hero


func before_test() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	root = Node3D.new()
	add_child(root)
	server = FakeServer.new()
	root.add_child(server)
	local = _hero(LOCAL_SLOT, "bleu", true)
	ally = _hero(ALLY_SLOT, "bleu", false)
	server.hero_list = [_hero(1, "rouge", false), local, _hero(3, "rouge", false), ally]
	mirror = MirrorScript.new()
	root.add_child(mirror)
	mirror.call("setup", null, server, null, 30.0)
	remote = FakeRemote.new()
	mirror.set("remote", remote)
	mirror.set("local_team", "bleu")
	mirror.call("apply_state", _state(RANCUNE_START, false))


func after_test() -> void:
	OS.remove_logger(catcher)
	if is_instance_valid(root):
		root.free()


func _hero(slot: int, team: String, is_local: bool) -> Hero:
	var h := Hero.new()
	h.slot = slot
	h.pvp_team = team
	h.is_local = is_local
	h.stat_block = StatCatalog.create_block()
	var body := Node3D.new()
	body.name = "Body"
	h.add_child(body)
	root.add_child(h)
	return h


func _state(bleu_rancune: float, heavy_on_bleu: bool) -> Dictionary:
	var s := Codec.blank()
	s["wave"] = 1
	s["clock"] = 300.0
	s["threshold"] = 22.0
	for team: String in Codec.TEAMS:
		s["teams"][team]["hp"] = HP_MAX
		s["teams"][team]["hp_max"] = HP_MAX
	s["teams"]["bleu"]["rancune"] = bleu_rancune
	if heavy_on_bleu:
		s["teams"]["bleu"]["curses"] = {"curse_heavy": 12.0}
	return s


func _pending_args(by: int) -> Array:
	var t := float(mirror.call("clock"))
	return ["bleu", "pack", "", by, PRICE, t, t + WINDOW_S]


func _hud() -> CanvasLayer:
	var hud := CanvasLayer.new()
	hud.set_script(HudScript)
	hud.set("director", mirror)
	root.add_child(hud)
	return hud


func test_ally_request_reaches_the_guest_and_its_confirmation_goes_to_the_host() -> void:
	var seen: Array = []
	mirror.connect("send_pending_changed", func(team: String, p: Dictionary) -> void: seen.append([team, p.duplicate()]))
	# Act : l'hôte annonce que l'allié (emplacement 4) attend un accord, puis ce poste confirme
	mirror.call("apply_event", "send_pending", _pending_args(ALLY_SLOT))
	var answer: Dictionary = mirror.call("confirm_send", "bleu", LOCAL_SLOT)
	# Assert
	assert_int(seen.size()).is_equal(1)
	assert_str(str((mirror.call("pending_send", "bleu") as Dictionary)["kind"])).is_equal("pack")
	assert_int(int((mirror.call("pending_send", "bleu") as Dictionary)["by"])).is_equal(ALLY_SLOT)
	assert_str(str(answer["reason"])).is_equal("pending")
	assert_array(remote.sent).is_equal([["pvp_confirm", {}]])


func test_requester_cannot_confirm_its_own_send_and_a_cleared_request_is_gone() -> void:
	mirror.call("apply_event", "send_pending", _pending_args(LOCAL_SLOT))
	# Act
	var own: Dictionary = mirror.call("confirm_send", "bleu", LOCAL_SLOT)
	mirror.call("apply_event", "send_pending", ["bleu", "", "", 0, 0.0, 0.0, 0.0])
	var after: Dictionary = mirror.call("confirm_send", "bleu", LOCAL_SLOT)
	# Assert
	assert_str(str(own["reason"])).is_equal("self")
	assert_str(str(after["reason"])).is_equal("none")
	assert_dict(mirror.call("pending_send", "bleu")).is_empty()
	assert_array(remote.sent).is_empty()


func test_rancune_gain_is_read_from_states_but_not_the_first_one() -> void:
	var gains: Array = []
	mirror.connect("rancune_gained", func(team: String, amount: float) -> void: gains.append([team, amount]))
	# Act : une dépense puis un gain
	mirror.call("apply_state", _state(RANCUNE_START - 4.0, false))
	mirror.call("apply_state", _state(RANCUNE_AFTER, false))
	# Assert
	assert_int(gains.size()).is_equal(1)
	assert_str(str(gains[0][0])).is_equal("bleu")
	assert_float(float(gains[0][1])).is_equal_approx(RANCUNE_AFTER - (RANCUNE_START - 4.0), 0.01)


func test_miniboss_announce_raises_the_signal_and_the_arrival_shaft() -> void:
	var seen: Array = []
	mirror.connect("miniboss_incoming", func(s: String, t: String, p: Vector3, d: float) -> void: seen.append([s, t, p, d]))
	# Act
	mirror.call("apply_event", "miniboss_incoming", ["rouge", "bleu", MINIBOSS_X, MINIBOSS_Z, MINIBOSS_DELAY_S])
	# Assert
	assert_array(seen).is_equal([["rouge", "bleu", Vector3(MINIBOSS_X, 0.0, MINIBOSS_Z), MINIBOSS_DELAY_S]])
	var shaft := root.get_node_or_null("PvpMinibossArrival") as Node3D
	assert_object(shaft).is_not_null()
	assert_vector(shaft.global_position).is_equal(Vector3(MINIBOSS_X, 0.0, MINIBOSS_Z))


func test_heavy_curse_slows_only_the_predicted_hero_and_chains_the_whole_team() -> void:
	var jump_before := float(local.stat_block.call("get_stat", &"jump_velocity_mult"))
	# Act : la malédiction arrive par l'événement de l'hôte
	mirror.call("apply_event", "curse_changed", ["bleu", "curse_heavy", true, "rouge"])
	# Assert
	var mult := float(((((GameData.get_domain("pvp")["modes"] as Dictionary)["debordement"] as Dictionary)["curses"]
		as Dictionary)["curse_heavy"] as Dictionary)["move_mult"])
	assert_float(float(local.stat_block.call("get_stat", &"jump_velocity_mult"))).is_equal_approx(jump_before * mult, 0.001)
	assert_float(float(ally.stat_block.call("get_stat", &"jump_velocity_mult"))).is_equal_approx(jump_before, 0.001)
	assert_object(local.get_node_or_null("Body/HeavyCurseFx")).is_not_null()
	assert_object(ally.get_node_or_null("Body/HeavyCurseFx")).is_not_null()
	# Act : levée par l'état suivant (sans la malédiction)
	mirror.call("apply_state", _state(RANCUNE_START, false))
	assert_float(float(local.stat_block.call("get_stat", &"jump_velocity_mult"))).is_equal_approx(jump_before, 0.001)


func test_bar_colors_match_the_host_rule() -> void:
	var deb: Dictionary = mirror.get("deb")
	# Act
	var neutral: Dictionary = mirror.call("enemy_bar_colors", "")
	var from_foe: Dictionary = mirror.call("enemy_bar_colors", "rouge")
	# Assert
	assert_object(neutral["fill"]).is_equal(Rules.enemy_bar_colors(deb, "")["fill"])
	assert_object(from_foe["fill"]).is_equal(Color(str(mirror.call("team_color", "rouge"))))


func test_hud_on_the_guest_runs_and_sends_through_the_host() -> void:
	var hud := _hud()
	for i in FRAMES:
		await get_tree().process_frame
	# Act : envoi du premier élément du menu, puis accord à une demande de l'allié
	hud.call("send_selected")
	mirror.call("apply_event", "send_pending", _pending_args(ALLY_SLOT))
	for i in FRAMES:
		await get_tree().process_frame
	hud.call("send_selected")
	# Assert
	assert_array(catcher.errors).is_empty()
	assert_int(remote.sent.size()).is_equal(2)
	assert_str(str(remote.sent[0][0])).is_equal("pvp_send")
	assert_array(remote.sent[1]).is_equal(["pvp_confirm", {}])
