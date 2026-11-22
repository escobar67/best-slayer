extends GdUnitTestSuite
## Plan multijoueur E06b : Interagir passe par la trame du héros (bit `InputFrame.INTERACT`), les points d'intérêt
## retiennent tous les héros présents, le Marchand et le Forgeron servent l'emplacement de celui qui agit.
## GDD Événements aléatoires règle 7 (« chaque joueur décide pour lui »), R-F5 ; GDD Multijoueur PVE, règle commune 6
## (une forge par joueur) ; GDD Monnaies & matériaux règle 7 (toute transaction passe par le serveur).
## Arène réelle à 2 héros sans bot : le héros 2 ne reçoit que les trames envoyées par le test (`submit_input`).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const LocalInputScript := preload("res://src/gameplay/player/local_input.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const Rng := preload("res://src/core/rng.gd")

var fixture: RefCounted
var arena: Node
var server: Node
var player: Node3D
var events: Node


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start(players: Array = Fixture.party(1, 1, false)) -> void:
	fixture.call("begin", players, "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, players.size())
	player = arena.get_node("Player") as Node3D
	events = arena.get_node("WaveManager").get("events")


## Trame « Interagir » envoyée au serveur pour l'emplacement `slot` (comme un joueur distant).
func _interact(slot: int) -> void:
	server.call("submit_input", slot, InputFrame.make(0, Vector2.ZERO, 0.0, InputFrame.INTERACT))


func _physics(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


## Pose le point d'intérêt actif sur le héros `a` et le héros `b` à 1 m (tous deux dans la zone de 2,2 m).
func _both_on_poi(a: Node3D, b: Node3D) -> Node3D:
	var poi := events.call("poi") as Node3D
	poi.global_position = a.global_position
	b.global_position = a.global_position + Vector3(1.0, 0.0, 0.0)
	await _physics(4)   # chevauchement des zones enregistré
	return poi


# --- InputFrame ------------------------------------------------------------------------------

func test_interact_bit_survives_to_dict_and_from_dict() -> void:
	# Arrange
	var frame := InputFrame.make(42, Vector2(0.5, -0.5), 1.25, InputFrame.INTERACT | InputFrame.ATTACK)
	# Act
	var back: RefCounted = InputFrame.from_dict(frame.call("to_dict"))
	# Assert
	assert_bool(bool(back.call("has", InputFrame.INTERACT))).is_true()
	assert_bool(bool(back.call("has", InputFrame.ATTACK))).is_true()
	assert_int(int(back.get("tick"))).is_equal(42)


func test_server_keeps_interact_when_it_sanitizes_a_frame() -> void:
	# Arrange : un bit inconnu (256) est retiré, Interagir est gardé
	var frame := InputFrame.make(0, Vector2.ZERO, 0.0, InputFrame.INTERACT | 256)
	# Act
	var clean: RefCounted = MatchServerScript.sanitize_frame(frame, 7)
	# Assert
	assert_int(int(clean.get("buttons"))).is_equal(InputFrame.INTERACT)


func test_local_input_turns_the_interact_key_into_the_interact_bit() -> void:
	# Arrange
	var reader: Node = auto_free(LocalInputScript.new())
	add_child(reader)
	var ev := InputEventAction.new()
	ev.action = &"interact"
	ev.pressed = true
	# Act
	reader.call("_unhandled_input", ev)
	var frame: RefCounted = reader.call("build_frame", 1, 0.0)
	# Assert
	assert_bool(bool(frame.call("has", InputFrame.INTERACT))).is_true()
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


# --- Autel du Pacte (règle 7) ------------------------------------------------------------------

## Deux héros sur l'autel : seul celui qui appuie conclut un pacte, pour SON emplacement (PV max et offre épique).
func test_only_the_hero_who_presses_makes_his_pact_on_the_altar() -> void:
	# Arrange
	await _start()
	events.call("start_event", "autel_pacte")
	var second := server.call("hero_in_slot", 2) as Node3D
	await _both_on_poi(player, second)
	var mine := float(player.get("max_health"))
	var his := float(second.get("max_health"))
	var poi := events.call("poi") as Node
	assert_bool(bool(poi.call("has_hero", player))).is_true()
	assert_bool(bool(poi.call("has_hero", second))).is_true()
	# Act : le joueur 2 appuie sur Interagir (sa trame), le joueur 1 ne fait rien
	_interact(2)
	await _physics(2)
	# Assert
	assert_dict(events.get("pacts") as Dictionary).is_equal({2: 1})
	assert_float(float(second.get("max_health"))).is_equal_approx(his * 0.9, 0.01)
	assert_float(float(player.get("max_health"))).is_equal_approx(mine, 0.001)
	assert_int(int(server.call("pending_offers", 2, true))).is_equal(1)
	assert_int(int(server.call("pending_offers", 1, true))).is_equal(0)


## Une même trame n'est lue qu'une fois : un appui = un pacte, même si le héros reste immobile sur l'autel.
func test_one_press_makes_one_pact() -> void:
	# Arrange
	await _start()
	events.call("start_event", "autel_pacte")
	var second := server.call("hero_in_slot", 2) as Node3D
	await _both_on_poi(player, second)
	# Act
	_interact(2)
	await _physics(6)
	# Assert
	assert_int(int(events.call("pacts_of", second))).is_equal(1)


# --- Marchand Louche ------------------------------------------------------------------------------

## Le joueur local occupe l'emplacement 2 : son appui ouvre SON étal, l'achat est payé avec SON or et va à SON héros.
func test_merchant_purchase_is_paid_by_the_buyer_and_goes_to_his_hero() -> void:
	# Arrange
	await _start(Fixture.party(2, 1, false))
	assert_int(int(player.get("slot"))).is_equal(2)
	var other := server.call("hero_in_slot", 1) as Node3D
	events.call("start_event", "marchand_louche")
	server.call("grant", 1, {"gold": 900})
	server.call("grant", 2, {"gold": 900})
	await _both_on_poi(player, other)
	var shop: Node = arena.get_node("HUD/MerchantShop")
	var own: Array = events.call("stock_of", 2)
	var price := int((own[0] as Dictionary)["price"])
	var item_id := str(((own[0] as Dictionary)["item"] as Dictionary)["id"])
	var gold_2 := int((server.call("wallet", 2) as RefCounted).call("amount", "gold"))
	var gold_1 := int((server.call("wallet", 1) as RefCounted).call("amount", "gold"))
	# Act : le joueur local (emplacement 2) interagit, puis achète la première ligne de l'étal
	_interact(2)
	await _physics(2)
	assert_bool(bool(shop.call("is_open"))).is_true()
	shop.call("_buy", 0)
	# Assert
	assert_int(int((server.call("wallet", 2) as RefCounted).call("amount", "gold"))).is_equal(gold_2 - price)
	assert_int(int((server.call("wallet", 1) as RefCounted).call("amount", "gold"))).is_equal(gold_1)
	assert_bool((player.get("inventory") as Dictionary).has(item_id)).is_true()
	assert_bool((other.get("inventory") as Dictionary).has(item_id)).is_false()
	assert_bool(get_tree().paused).is_false()


## L'appui d'un allié au marchand n'ouvre pas l'étal du joueur local (il s'ouvrirait sur l'écran de l'allié).
func test_ally_at_the_merchant_does_not_open_the_local_shop() -> void:
	# Arrange
	await _start()
	var second := server.call("hero_in_slot", 2) as Node3D
	events.call("start_event", "marchand_louche")
	await _both_on_poi(player, second)
	var shop: Node = arena.get_node("HUD/MerchantShop")
	var asked: Array = []
	events.connect("merchant_requested", func(slot: int) -> void: asked.append(slot))
	# Act
	_interact(2)
	await _physics(2)
	# Assert
	assert_array(asked).is_equal([2])
	assert_bool(bool(shop.call("is_open"))).is_false()


## Étal par joueur (règle anti-sabotage) : chacun a le sien, tiré pour son héros ; acheter dans le sien ne vide pas celui
## de l'allié.
func test_each_player_has_his_own_merchant_stall() -> void:
	# Arrange
	await _start()
	var second := server.call("hero_in_slot", 2) as Node3D
	events.call("start_event", "marchand_louche")
	server.call("grant", 2, {"gold": 900})
	await _both_on_poi(player, second)
	var mine: Array = events.call("stock_of", 1)
	var his: Array = events.call("stock_of", 2)
	# Act : le joueur 2 achète la première ligne de SON étal
	var answer: Dictionary = events.call("request_buy", second, 0)
	# Assert
	assert_bool(bool(answer["ok"])).is_true()
	assert_int(mine.size()).is_greater(0)
	assert_int(his.size()).is_greater(0)
	assert_bool(mine == his).is_false()   # deux tirages distincts (flux merchant:1 et merchant:2)
	assert_bool(bool((his[0] as Dictionary)["sold"])).is_true()
	assert_bool(bool((mine[0] as Dictionary)["sold"])).is_false()


## Garde serveur : un héros étranger à la partie (aucun emplacement) ne paie jamais avec le portefeuille du joueur 1.
func test_hero_outside_the_match_cannot_buy_with_player_one_gold() -> void:
	# Arrange
	await _start()
	events.call("start_event", "marchand_louche")
	server.call("grant", 1, {"gold": 900})
	var stranger := (load(Fixture.PLAYER_SCENE) as PackedScene).instantiate() as Node3D
	stranger.set("is_local", false)
	arena.add_child(stranger)
	stranger.global_position = player.global_position + Vector3(0.5, 0.0, 0.0)
	await _both_on_poi(player, stranger)
	var gold_1 := int((server.call("wallet", 1) as RefCounted).call("amount", "gold"))
	# Act
	var answer: Dictionary = events.call("request_buy", stranger, 0)
	# Assert
	assert_bool(bool(answer["ok"])).is_false()
	assert_int(int((server.call("wallet", 1) as RefCounted).call("amount", "gold"))).is_equal(gold_1)
	assert_int(int(events.call("buyer_slot", stranger))).is_equal(0)


# --- Faille : deux appuis au même tick --------------------------------------------------------------------

## Deux héros appuient au même tick sur la Faille : un seul l'ouvre, le plus petit emplacement, même si l'autre est
## entré le premier dans la zone (ordre déterministe).
func test_two_presses_on_the_rift_in_one_tick_open_it_once_for_the_smallest_slot() -> void:
	# Arrange : le héros 2 entre dans la zone avant le héros 1
	await _start()
	var second := server.call("hero_in_slot", 2) as Node3D
	var rift: Node = arena.get_node("WaveManager").get("rift")
	rift.call("_spawn_portal")
	var portal := rift.call("portal") as Node3D
	player.global_position = portal.global_position + Vector3(8.0, 0.0, 0.0)
	second.global_position = portal.global_position
	await _physics(4)
	player.global_position = portal.global_position + Vector3(0.8, 0.0, 0.0)
	await _physics(4)
	var opened: Array = []
	rift.connect("rift_accepted", func(slot: int) -> void: opened.append(slot))
	# Act
	_interact(2)
	_interact(1)
	await _physics(2)
	# Assert
	assert_array(opened).is_equal([1])


# --- Héros local parti -------------------------------------------------------------------------------------

## Le joueur local a quitté la partie : l'interface ne sert plus aucun emplacement (0, jamais le joueur 1 d'un autre) et
## l'abandon du menu ne termine pas la partie des autres.
func test_after_the_local_player_left_the_ui_serves_no_slot() -> void:
	# Arrange
	await _start(Fixture.party(1, 2, false))
	var hud: Node = arena.get_node("HUD")
	# Act
	server.call("abandon", 1)
	await get_tree().process_frame
	arena.get_node("WaveManager").call("abandon")
	# Assert
	assert_int(Feedback.local_slot(hud)).is_equal(0)
	assert_bool(bool(server.call("is_over"))).is_false()
	var forge: Node = hud.get_node("ForgeShop")
	forge.call("open")
	assert_bool((forge.get("_panel") as Control).visible).is_false()


# --- Forgeron (une forge par joueur) --------------------------------------------------------------

## Le héros 2 forge l'arme de SON héros avec SON portefeuille ; la forge du joueur 1 ne bouge pas.
func test_hero_two_uses_his_own_forge_and_wallet() -> void:
	# Arrange
	await _start()
	server.call("grant", 2, {"gold": 400, "ferrite": 10})
	var offer: Dictionary = server.call("forge_offer", 2)
	var track := str(((offer["tracks"] as Array)[0] as Dictionary)["id"])
	var cost: Dictionary = server.call("forge_cost", 2)
	var gold_1 := int((server.call("wallet", 1) as RefCounted).call("amount", "gold"))
	var gold_2 := int((server.call("wallet", 2) as RefCounted).call("amount", "gold"))
	# Act
	var reason := str(server.call("buy_at_forge", RunForge.TRACK_PREFIX + track, 2))
	# Assert
	assert_str(reason).is_empty()
	assert_bool(bool(server.call("can_use_forge", 2))).is_true()
	assert_int(int((server.call("wallet", 2) as RefCounted).call("amount", "gold"))).is_equal(gold_2 - int(cost["gold"]))
	assert_int(int((server.call("wallet", 1) as RefCounted).call("amount", "gold"))).is_equal(gold_1)
	assert_int(int((server.call("forge_state", 2) as Dictionary)["rank"])).is_equal(1)
	assert_int(int((server.call("forge_state", 1) as Dictionary)["rank"])).is_equal(0)
	assert_str(str(server.call("forge_hero_id", 2))).is_equal(str((server.call("hero_in_slot", 2) as Node).get("hero_id")))


## Un héros à terre ne peut pas utiliser sa forge ; l'allié vivant garde la sienne.
func test_dead_hero_cannot_use_his_forge_but_his_ally_can() -> void:
	# Arrange
	await _start()
	var second := server.call("hero_in_slot", 2) as Node3D
	# Act
	second.call("_die")
	# Assert
	assert_bool(bool(server.call("can_use_forge", 2))).is_false()
	assert_bool(bool(server.call("can_use_forge", 1))).is_true()
