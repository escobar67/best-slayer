extends GdUnitTestSuite
## Événements aléatoires dans l'arène (GDD Événements aléatoires : R1, R3, R4, F2, F4 ; CA-01, CA-02, CA-04, CA-05).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const StatBlock := preload("res://src/gameplay/stats/stat_block.gd")

var arena: Node
var wm: Node
var director: Node
var player: Node3D
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


## Le profil réel n'est jamais touché : dossier de test et profil neuf.
func before_test() -> void:
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_events_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	director = wm.get("events")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	Rng.authority_override = -1
	Engine.time_scale = 1.0
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func test_director_is_created_in_the_arena() -> void:
	assert_object(director).is_not_null()
	assert_object(arena.get_node_or_null("EventDirector")).is_same(director)


## R1 : une fenêtre après la vague 3 tire un événement ; pas après la vague 4.
func test_window_after_wave_three_starts_one_event() -> void:
	# Act
	var none := str(director.call("on_wave_cleared", 4, false))
	var id := str(director.call("on_wave_cleared", 3, false))
	# Assert
	assert_str(none).is_empty()
	assert_str(id).is_not_empty()
	assert_str(str(director.get("active_id"))).is_equal(id)


## La fin de vague du directeur de vagues ouvre bien la fenêtre (branchement réel).
func test_wave_three_end_opens_a_window() -> void:
	# Arrange
	wm.set("current_wave", 3)
	# Act
	wm.call("_end_wave")
	# Assert
	assert_str(str(director.get("active_id"))).is_not_empty()


## R4 / CA-02 : pas de fenêtre quand un boss suit la pause, et un boss retire l'événement en cours.
func test_no_event_with_a_boss() -> void:
	# Act / Assert : boss juste après
	assert_str(str(director.call("on_wave_cleared", 3, true))).is_empty()
	# Arrange : un autel en place
	director.call("start_event", "autel_pacte")
	await get_tree().process_frame
	# Act : un boss apparaît
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0)
	await get_tree().process_frame
	# Assert
	assert_str(str(director.get("active_id"))).is_empty()
	assert_int(get_tree().get_nodes_in_group("event_poi").filter(func(n: Node) -> bool:
		return not n.is_queued_for_deletion()).size()).is_equal(0)


## CA-01 : même graine ⇒ même événement et même emplacement de l'autel.
func test_same_seed_gives_same_event_and_altar_position() -> void:
	# Arrange
	var seed_value := 777001
	Rng.begin_match(seed_value)
	var first_id := str(director.call("on_wave_cleared", 3, false))
	director.call("clear", "test")
	director.call("start_event", "autel_pacte")
	var first_pos: Vector3 = (director.call("altar") as Node3D).position
	director.call("clear", "test")
	# Act
	Rng.begin_match(seed_value)
	var second_id := str(director.call("on_wave_cleared", 3, false))
	director.call("clear", "test")
	director.call("start_event", "autel_pacte")
	var second_pos: Vector3 = (director.call("altar") as Node3D).position
	# Assert
	assert_str(second_id).is_equal(first_id)
	assert_vector(second_pos).is_equal(first_pos)


## F2 : le pacte retire 10 % des PV max et ouvre l'offre épique du joueur.
func test_pact_lowers_max_health_and_opens_an_epic_offer() -> void:
	# Arrange
	director.call("start_event", "autel_pacte")
	var before := float(player.get("max_health"))
	var made := []
	director.connect("pact_made", func(slot: int, n: int) -> void: made.append([slot, n]))
	# Act
	var answer: Dictionary = director.call("request_pact", player)
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert
	assert_bool(bool(answer["ok"])).is_true()
	assert_float(float(player.get("max_health"))).is_equal_approx(before * 0.9, 0.01)
	assert_array(made).contains_exactly([[1, 1]])
	var offers: Node = arena.get_node("LevelUpUI")
	assert_bool(bool(offers.get("_open")) or int(offers.call("pending_count")) > 0).is_true()


## CA-05 : au plancher de PV max, le pacte est refusé et rien ne change.
func test_pact_refused_at_the_health_floor() -> void:
	# Arrange : trois pactes conclus (il reste 50,4 % des PV max de base)
	director.call("start_event", "autel_pacte")
	for i in 3:
		assert_bool(bool((director.call("request_pact", player) as Dictionary)["ok"])).is_true()
	var before := float(player.get("max_health"))
	# Act
	var answer: Dictionary = director.call("request_pact", player)
	# Assert
	assert_bool(bool(answer["ok"])).is_false()
	assert_str(str(answer["reason"])).is_equal("floor")
	assert_float(float(player.get("max_health"))).is_equal(before)


## Aucune limite de nombre : des PV max regagnés en cours de partie rouvrent l'autel après le plancher.
func test_regained_max_health_allows_more_pacts() -> void:
	# Arrange : trois pactes, l'autel refuse le quatrième
	director.call("start_event", "autel_pacte")
	for i in 3:
		director.call("request_pact", player)
	assert_str(str(director.call("pact_refusal", player))).is_equal("floor")
	var base := float(player.call("stat", "max_health")) / 0.504
	# Act : le héros regagne des PV max (objet)
	player.call("add_item", {"id": "test_coeur", "stats": {"max_health_add": base * 0.5}})
	var answer: Dictionary = director.call("request_pact", player)
	# Assert
	assert_bool(bool(answer["ok"])).is_true()
	assert_int(int(director.call("pacts_of", player))).is_equal(4)


## R3 / CA-04 : un autel ignoré disparaît à la fin de son temps, sans aucun coût.
func test_ignored_altar_expires_without_cost() -> void:
	# Arrange
	director.call("start_event", "autel_pacte")
	var before := float(player.get("max_health"))
	var altar_node: Node = director.call("altar")
	director.set("time_left", 0.01)
	# Act
	await get_tree().physics_frame
	await get_tree().physics_frame
	await get_tree().process_frame
	# Assert
	assert_str(str(director.get("active_id"))).is_empty()
	assert_bool(is_instance_valid(altar_node) and not altar_node.is_queued_for_deletion()).is_false()
	assert_float(float(player.get("max_health"))).is_equal(before)


## F4 : l'anomalie pose sa règle sur le héros pendant sa durée, puis la retire entièrement. La Rage (+0,4 de dégâts en
## couche add) passe par les rendements décroissants (GDD Multijoueur PVE F12, K = 3) : ×1,353 au niveau 1.
func test_anomaly_applies_then_removes_its_rule() -> void:
	# Arrange
	var base := float(player.call("stat", "damage_mult"))
	var k := float(GameData.get_domain("stats")["stats"]["damage_mult"].get("soft_cap", 0.0))
	# Act
	director.call("start_event", "anomalie_rage")
	# Assert
	assert_float(base).is_equal(1.0)
	assert_float(float(player.call("stat", "damage_mult"))).is_equal_approx(1.0 + StatBlock.soft_capped(0.4, k), 0.0001)
	director.call("clear", "expired")
	assert_float(float(player.call("stat", "damage_mult"))).is_equal_approx(base, 0.0001)


## Suspension : les pactes sont reposés à la reprise (sinon suspendre rendrait les PV max sacrifiés).
func test_pacts_survive_suspension() -> void:
	# Arrange
	director.call("start_event", "autel_pacte")
	var before := float(player.get("max_health"))
	director.call("request_pact", player)
	var saved: Dictionary = director.call("snapshot")
	(player.get("stat_block") as RefCounted).call("remove_source", "event:autel_pacte:0")
	assert_float(float(player.get("max_health"))).is_equal_approx(before, 0.01)
	# Act
	director.call("restore", saved)
	# Assert
	assert_float(float(player.get("max_health"))).is_equal_approx(before * 0.9, 0.01)
	assert_int(int((director.get("pacts") as Dictionary)[1])).is_equal(1)


## Un événement remplacé pendant le délai d'annonce n'est pas annoncé : seul le bandeau du dernier s'affiche.
func test_banner_announces_only_the_event_still_active() -> void:
	# Arrange
	var banner := arena.get_node("HUD").get("banner") as Label
	var delay := float(GameData.get_domain("events")["announce_delay"])
	banner.text = ""
	# Act : un autel, remplacé par une anomalie au milieu de son délai d'annonce
	director.call("start_event", "autel_pacte")
	await get_tree().create_timer(delay * 0.5).timeout
	director.call("start_event", "anomalie_rage")
	await get_tree().create_timer(delay * 0.5 + 0.15).timeout   # l'annonce de l'autel serait tombée ici
	# Assert
	assert_str(banner.text).is_not_equal("Autel du Pacte")
	await get_tree().create_timer(delay * 0.5).timeout
	assert_str(banner.text).is_equal("Anomalie : Rage du Sang")


# --- Marchand Louche (F1, R6, CA-03) -------------------------------------------------------------

func _gold() -> int:
	return int((wm.get("server").call("wallet", 1) as RefCounted).call("amount", "gold"))


## Trois objets à l'étal, chacun avec un prix remisé ; le point d'intérêt du marchand est posé.
func test_merchant_sets_up_a_discounted_stall() -> void:
	# Act
	director.call("start_event", "marchand_louche")
	# Assert
	var stock: Array = director.get("stock")
	assert_int(stock.size()).is_equal(3)
	assert_object(arena.get_node_or_null("EventMerchant")).is_not_null()
	var merchant: Dictionary = GameData.get_domain("events")["events"]["marchand_louche"]
	for entry: Dictionary in stock:
		assert_bool(str(entry["item"]["rarity"]) in ["rare", "super_rare", "epique", "legendaire"]).is_true()
		var base := float(merchant["base_price"][str(entry["item"]["rarity"])])
		assert_int(int(entry["price"])).is_between(roundi(base * 0.4) - 1, roundi(base * 0.7) + 1)


## Achat : l'or est débité du prix, l'objet rejoint l'inventaire, l'article ne se revend pas.
func test_buying_spends_gold_and_gives_the_item_once() -> void:
	# Arrange
	director.call("start_event", "marchand_louche")
	wm.get("server").call("grant", 1, {"gold": 500})
	var entry: Dictionary = (director.get("stock") as Array)[0]
	var id := str(entry["item"]["id"])
	var gold_before := _gold()
	var owned_before := int((player.get("inventory") as Dictionary).get(id, 0))
	# Act
	var answer: Dictionary = director.call("request_buy", player, 0)
	var second: Dictionary = director.call("request_buy", player, 0)
	# Assert
	assert_bool(bool(answer["ok"])).is_true()
	assert_int(_gold()).is_equal(gold_before - int(entry["price"]))
	assert_int(int((player.get("inventory") as Dictionary).get(id, 0))).is_equal(owned_before + 1)
	assert_bool(bool(second["ok"])).is_false()
	assert_int(_gold()).is_equal(gold_before - int(entry["price"]))


## Sans assez d'or : refus avec le manque annoncé, rien n'est débité ni donné.
func test_buying_without_enough_gold_is_refused() -> void:
	# Arrange
	director.call("start_event", "marchand_louche")
	(wm.get("server").call("wallet", 1) as RefCounted).call("set_amount", "gold", 0)
	var items_before := (player.get("picked_items") as Array).size()
	# Act
	var answer: Dictionary = director.call("request_buy", player, 0)
	# Assert
	assert_bool(bool(answer["ok"])).is_false()
	assert_str(str(answer["reason"])).contains("Il manque")
	assert_int(_gold()).is_equal(0)
	assert_int((player.get("picked_items") as Array).size()).is_equal(items_before)


## R6 : un objet maudit applique vraiment son inconvénient au héros qui l'achète.
func test_cursed_item_applies_its_drawback() -> void:
	# Arrange : un étal dont le premier article est maudit (−20 PV max), sans autre effet sur les PV
	director.call("start_event", "marchand_louche")
	var stock: Array = director.get("stock")
	stock[0] = {"item": {"id": "test_maudit", "name": "Babiole", "rarity": "commun", "description": "",
		"stats": {"max_health_add": -20}, "curse": "−20 PV max"}, "price": 1, "discount": 0.5, "cursed": true,
		"curse": "−20 PV max", "pitch": "", "sold": false}
	wm.get("server").call("grant", 1, {"gold": 50})
	var before := float(player.get("max_health"))
	# Act
	director.call("request_buy", player, 0)
	# Assert
	assert_float(float(player.get("max_health"))).is_equal_approx(before - 20.0, 0.01)


## CA-03 : la boutique écrit l'inconvénient d'un objet maudit avant l'achat ; Interagir ouvre l'étal et met en pause.
func test_shop_shows_the_curse_before_purchase() -> void:
	# Arrange
	director.call("start_event", "marchand_louche")
	var stock: Array = director.get("stock")
	(stock[1] as Dictionary)["cursed"] = true
	(stock[1] as Dictionary)["curse"] = "−20 PV max"
	var shop: Node = arena.get_node("HUD/MerchantShop")
	# Act
	director.call("open_merchant", player)
	await get_tree().process_frame
	# Assert
	assert_bool(bool(shop.call("is_open"))).is_true()
	assert_bool(get_tree().paused).is_true()
	var curses := shop.find_children("Curse", "Label", true, false)
	var texts := curses.map(func(l: Node) -> String: return (l as Label).text)
	assert_bool(texts.has("Maudit : −20 PV max")).is_true()
	assert_int(shop.find_children("Pitch", "Label", true, false).size()).is_equal(3)


## Le marchand part à la fin de son temps : l'étal se ferme, la partie reprend, rien n'est débité.
func test_merchant_leaves_and_closes_the_shop() -> void:
	# Arrange
	director.call("start_event", "marchand_louche")
	var shop: Node = arena.get_node("HUD/MerchantShop")
	director.call("open_merchant", player)
	await get_tree().process_frame
	var gold_before := _gold()
	# Act
	director.call("clear", "expired")
	await get_tree().process_frame
	# Assert
	assert_bool(bool(shop.call("is_open"))).is_false()
	assert_bool(get_tree().paused).is_false()
	assert_int((director.get("stock") as Array).size()).is_equal(0)
	assert_int(_gold()).is_equal(gold_before)

