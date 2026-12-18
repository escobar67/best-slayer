extends GdUnitTestSuite
## Objets spéciaux PvP dans la vraie arène (GDD multijoueur-pvp D4) : l'offre de niveau d'un héros de PvP a une 3e carte
## spéciale, la prendre la compte dans `special_count`, et le Pacte de sang soigne sur un coup porté à un héros adverse.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const PvpItems := preload("res://src/gameplay/items/pvp_items.gd")

var fixture: RefCounted
var arena: Node
var server: Node


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", Fixture.party(1, 1, false), "pvp")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	HitQuery.pvp_active = false


func _start() -> Array:
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	return server.call("heroes")


func test_level_offer_third_card_is_special_and_counts_when_taken() -> void:
	# Arrange
	var heroes: Array = await _start()
	var a: Node3D = heroes[0]
	var slot := int(server.call("slot_of_hero", a))
	# Act
	var id := int(server.call("reserve_offer", slot, false, 2))
	var items: Array = (server.call("offer_info", id) as Dictionary)["items"]
	var card: Dictionary = items[2]
	var answer: Dictionary = server.call("request_offer_choice", slot, id, 2)
	# Assert
	assert_bool(bool(card.get("pvp", false))).is_true()
	assert_bool(bool(answer["ok"])).is_true()
	assert_int(int(a.call("special_count", str(card["special"])))).is_equal(1)


func test_blood_pact_heals_on_hit_against_enemy_hero() -> void:
	# Arrange
	var heroes: Array = await _start()
	var a: Node3D = heroes[0]
	var b: Node3D = heroes[1]
	a.call("add_item", PvpItems.card(PvpItems.catalog(), "pacte_sang"))
	var max_hp := float(a.get("max_health"))
	a.set("health", max_hp * 0.5)
	b.set("health", float(b.get("max_health")))
	# Act
	var dealt := Combat.hit(b, 400.0, a.global_position, 0.0, a.call("_hero_opts", {"tag": "test"}))
	# Assert : soin = 4 % des dégâts infligés (plafond de 5 %/s des PV max)
	assert_int(dealt).is_greater(0)
	var expected := minf(dealt * 0.04, max_hp * 0.05)
	assert_float(float(a.get("health"))).is_equal_approx(max_hp * 0.5 + expected, 0.01)
	assert_int(int(a.call("special_count", "pacte_sang"))).is_equal(1)


func test_level_offer_is_attack_defense_special() -> void:
	# Arrange (audit objets PvP 2026-12-13 §2.3, 2.4)
	var heroes: Array = await _start()
	var a: Node3D = heroes[0]
	var slot := int(server.call("slot_of_hero", a))
	# Act
	var id := int(server.call("reserve_offer", slot, false, 2))
	var items: Array = (server.call("offer_info", id) as Dictionary)["items"]
	# Assert : attaque ou augment de kit, défense ou augment de kit, spéciale ; jamais au-dessus de super rare
	assert_int(items.size()).is_equal(3)
	assert_bool(bool((items[2] as Dictionary).get("pvp", false))).is_true()
	for it: Dictionary in items:
		assert_array(["commun", "rare", "super_rare"]).contains([str(it["rarity"])])
	for i in 2:
		var it: Dictionary = items[i]
		assert_bool(bool(it.get("pvp_base", false)) or it.has("kit")).is_true()
